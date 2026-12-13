#!/bin/bash
set -euo pipefail
case "${1:-}" in clang-link|metal|package) ;; *) exit 64;; esac
work="$RUNNER_TEMP/manx-private"
label=$(<"$work/roms/display-name.txt")
exec "$work/source/ports/manx_ios/native/build_iphoneos.sh" \
    "$work/recomp" "$work/arm64-scsp/libmanx-scsp.a" "$work/roms" "$work/output" \
    "$label" "$work/roms/AppIcon.png" "$1"
