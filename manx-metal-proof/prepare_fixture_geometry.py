#!/usr/bin/env python3
# Fixture self-contained only when read with exact pinned v0.11 source.
import hashlib,pathlib,sys
raw=pathlib.Path(sys.argv[1]).read_bytes()
expected="c1686324838fa65b7168301292bee1be78d60439051268ce2229d95c2db9edbc"
assert hashlib.sha256(raw).hexdigest()==expected, "expected exact delivered v0.11 geometry.c"
src=raw.decode()
original="""    if (min_x >= max_x || min_y >= max_y) return;

    float area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);"""
assert src.count(original)==1
# Unbinned path has these disabled. The binned replay changes only tile x scissor;
# the normal renderer already has y scissor at the band boundaries.
src=src.replace(original,"""    if (fixture_clip_x_min >= 0 && min_x < fixture_clip_x_min) min_x = fixture_clip_x_min;
    if (fixture_clip_x_max >= 0 && max_x > fixture_clip_x_max) max_x = fixture_clip_x_max;
"""+original)
pathlib.Path("fixture_geometry.inc").write_text(
    "static int fixture_clip_x_min=-1,fixture_clip_x_max=-1;\n"+src)
