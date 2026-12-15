#!/bin/sh
set -eu
export LC_ALL=C
summary() {
    printf '%s\n' "$1"
    if [ -n "${GITHUB_STEP_SUMMARY:-}" ]; then printf '%s\n' "$1" >> "$GITHUB_STEP_SUMMARY"; fi
}
[ "$(uname -s)" = Darwin ] || { echo 'Full Apple Xcode host required' >&2; exit 68; }
case "${1:-}" in
  compile)
    shasum -a 256 fixture-edge.bin fixture-odd.bin fixture-native.bin
    xcodebuild -version
    for sdk in macosx iphoneos; do
      xcrun --sdk "$sdk" --show-sdk-version
      xcrun --sdk "$sdk" metal -std=metal3.0 -O2 -fno-fast-math -ffp-contract=off -I. -c manx_tile.metal -o "manx-tile-$sdk.ir"
      xcrun --sdk "$sdk" metal -o "manx-tile-$sdk.metallib" "manx-tile-$sdk.ir"
      test -s "manx-tile-$sdk.metallib"
    done
    xcrun --sdk macosx clang -O2 -fobjc-arc -framework Foundation -framework Metal verify_metal.m -o verify_metal
    test -x verify_metal
    summary 'Offline compile PASS: macOS and iPhoneOS Metal libraries, plus macOS parity verifier.'
    ;;
  compare)
    rc=0
    ./verify_metal manx-tile-macosx.metallib fixture-edge.bin fixture-odd.bin fixture-native.bin || rc=$?
    case "$rc" in
      0) summary 'Hardware parity PASS on this macOS host: 21 exact comparisons (three synthetic fixtures × seven). iPhone behavior and timing remain unverified.' ;;
      69)
        summary 'Hardware parity SKIPPED: MTLCreateSystemDefaultDevice returned nil; this is compile-only evidence.'
        printf '%s\n' '::notice title=Hardware parity not run::No Metal device is visible in this runner; this job did not validate GPU execution.'
        ;;
      *) summary "Hardware parity FAILED: verifier exited with code $rc (not an unavailable-device skip)."; exit "$rc" ;;
    esac
    ;;
  *) echo "Usage: $0 compile|compare" >&2; exit 64 ;;
esac
