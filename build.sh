#!/bin/bash
set -euo pipefail

W=$(cd "$(dirname "$0")" && pwd)
NDK="${NDK:-${ANDROID_NDK_HOME:-/opt/android-ndk}}"
PREBUILT="$NDK/toolchains/llvm/prebuilt/linux-x86_64"
CXX="$PREBUILT/bin/aarch64-linux-android34-clang++"
ROM_TREE="${ROM_TREE:-$W/../vendor-tree}"
V64="${V64:-$ROM_TREE/system/system/lib64}"
PLATFORM_INC="${PLATFORM_INC:-$W/scripts_include/platform}"

BUILD="$W/build"
AIDL_GEN="$BUILD/aidlgen"
SHLIB_SONAME="vendor.oplus.hardware.displaycolorfeature-V1-ndk.so"
OUT="$BUILD/vendor.oplus.hardware.displaycolorfeature-service"

AIDL_BIN="/usr/bin/aidl"
AIDL_VERSION=1
AIDL_HASH="d6787dd098a56609b744bb3fa3a0fdc00f9f2513"
AIDL_ROOT="$W/aidl"
AIDL_PKG="vendor/oplus/hardware/displaycolorfeature"

echo "=== Generating AIDL NDK Headers ==="
rm -rf "$BUILD/obj"
mkdir -p "$BUILD/obj" "$AIDL_GEN"

"$AIDL_BIN" -I "$AIDL_ROOT" --structured --stability=vintf --lang=ndk \
    --version "$AIDL_VERSION" --hash="$AIDL_HASH" \
    -o "$AIDL_GEN" --header_out "$AIDL_GEN" \
    "$AIDL_ROOT/$AIDL_PKG/DisplayColorFeatureType.aidl" \
    "$AIDL_ROOT/$AIDL_PKG/IDisplayColorFeature.aidl"

INCLUDES=(
    -I "$W/platform_abi"
    -I "$W/scripts_include"
    -I "$AIDL_GEN"
    -I "$PLATFORM_INC"
    -I "$W/src"
)

CXXFLAGS=(
    -std=c++17
    -fPIC
    -Wall
    -O2
    -fno-rtti
    -fvisibility=hidden
    "${INCLUDES[@]}"
)

echo "=== Compiling Service Translation Units ==="
"$CXX" "${CXXFLAGS[@]}" -c "$W/src/DisplayColorFeatureService.cpp" -o "$BUILD/obj/DisplayColorFeatureService.o"
"$CXX" "${CXXFLAGS[@]}" -c "$W/src/main.cpp" -o "$BUILD/obj/main.o"

echo "=== Linking Service Binary ==="
"$CXX" -fPIE -pie -nostdlib++ \
    "$BUILD/obj/DisplayColorFeatureService.o" \
    "$BUILD/obj/main.o" \
    -L "$V64" \
    -l:vendor.oplus.hardware.displaycolorfeature-V1-ndk.so \
    -lc++ -lbinder_ndk -llog \
    -Wl,-rpath,/vendor/lib64 -Wl,-rpath,/system/lib64 \
    -Wl,--no-as-needed \
    -o "$OUT"

echo "  $OUT ($(stat -c%s "$OUT") bytes)"
file "$OUT"
"$PREBUILT/bin/llvm-readelf" -d "$OUT" | grep -E "NEEDED|RUNPATH" || true

echo "=== Build Complete ==="
