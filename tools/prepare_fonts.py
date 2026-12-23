"""Resolve four same-date font atlas collisions in the private RU copy only."""
from pathlib import Path
import struct
import tempfile

root = Path(__file__).resolve().parents[1]
data = root / "work/native-ru/Data"
if data.resolve() != data:
    raise SystemExit("Expected private Data directory")
target = data / "KM_FontsRU.vdf"
source = Path.home() / "Library/Application Support/Steam/steamapps/common/TheChroniclesOfMyrtana/Data" / target.name
if target.is_symlink() or target.samefile(source):
    raise SystemExit("Refusing shared font file")
original = source.read_bytes()
updated = bytearray(original)
# One DOS time tick later than KM_Textures.mod. ZenKit retains the first file on ties.
if struct.unpack_from("<I", original, 280)[0] != 0xEC210000:
    raise SystemExit("Unknown font revision, review archive dates")
struct.pack_into("<I", updated, 280, 0xEC210001)
current = target.read_bytes()
if current != updated:
    if current != original:
        raise SystemExit("Local font copy differs from Steam")
    with tempfile.NamedTemporaryFile(dir=data.parent, delete=False) as tmp:
        tmp.write(updated)
    Path(tmp.name).replace(target)
