"""Stage an explicitly enumerated private input ZIP without extracting arbitrary paths."""
import shutil
import struct
import sys
from pathlib import Path
from zipfile import ZipFile

SIZES = {
    "program.bin": 0x200000, "data.bin": 37748736, "polygons.bin": 0x1000000,
    "textures.bin": 0x400000, "copro_tables.bin": 0x40000, "copro_data.bin": 0x800000,
    "sound_program.bin": 0x80000, "sound_samples.bin": 0x800000, "twin.eeprom": 128,
}
SPECIAL = {"display-name.txt": 200, "AppIcon.png": 8000000}

with ZipFile(sys.argv[1]) as archive:
    files = archive.infolist()
    if len(files) != len(SIZES) + len(SPECIAL) or {f.filename for f in files} != SIZES.keys() | SPECIAL.keys():
        raise ValueError("Input list mismatch")
    for f in files:
        if f.filename in SIZES and f.file_size != SIZES[f.filename]:
            raise ValueError("Input size mismatch")
        if f.filename in SPECIAL and not 0 < f.file_size <= SPECIAL[f.filename]:
            raise ValueError("Metadata size mismatch")
    label = archive.read("display-name.txt").decode("utf-8").strip()
    if not label or any(ord(c) < 32 for c in label):
        raise ValueError("Invalid approved display name")
    with archive.open("AppIcon.png") as stream:
        header = stream.read(24)
    if len(header) != 24 or header[:8] != b"\x89PNG\r\n\x1a\n" or header[12:16] != b"IHDR" or struct.unpack(">II", header[16:24]) != (1024, 1024):
        raise ValueError("Invalid icon")
    target = Path(sys.argv[2])
    target.mkdir()
    for f in files:
        with archive.open(f) as source, (target / f.filename).open("xb") as output:
            shutil.copyfileobj(source, output)
