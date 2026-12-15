#!/usr/bin/env sh
set -eu
case "${1:-}" in "")
    echo "Usage: $0 /path/to/exact/manx-v0.11/source [--write-fixtures]" >&2
    exit 64;;
esac
SRC="$1"
python3 prepare_fixture_geometry.py "$SRC/src/geometry.c"
case "$(uname -s)" in
  Darwin) strip_flags="-Wl,-dead_strip" ;;
  Linux) strip_flags="-Wl,--gc-sections" ;;
  *) echo "Compiler dead code removal option not known" >&2; exit 64 ;;
esac
cc -O2 -std=gnu17 -ffunction-sections -fdata-sections -ffp-contract=off -fno-fast-math \
  -I"$SRC/include" test_manx_tile.c manx_tile_bins.c "$strip_flags" -lm -o test-tile
if [ "${2:-}" = "--write-fixtures" ]; then
  ./test-tile --write-fixtures
else
  ./test-tile
fi
