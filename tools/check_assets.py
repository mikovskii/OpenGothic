"""Static checks for this Archolos RU profile. Does not execute scripts or DLLs."""
from collections import defaultdict
from configparser import ConfigParser
from pathlib import Path
import bisect
import struct
import sys


def require(ok, message):
    if not ok:
        raise ValueError(message)


def entries(path):
    with path.open("rb") as stream:
        stream.seek(272)
        count, _, stamp, _, offset, _ = struct.unpack("<6I", stream.read(24))
        length = path.stat().st_size
        require(offset + count * 80 <= length, f"Bad index in {path}")
        stream.seek(offset)
        for _ in range(count):
            name, pos, size, flags, _ = struct.unpack("<64s4I", stream.read(80))
            if flags & 0x80000000:
                continue
            require(pos + size <= length, f"Bad extent in {path}: {name}")
            yield name.rstrip(b" \0").upper(), (path, pos, size, stamp)


def symbols(data, routines):
    count = struct.unpack_from("<I", data, 1)[0]
    pos = 5 + 4 * count
    for _ in range(count):
        named = struct.unpack_from("<I", data, pos)[0]
        pos += 4
        name = b""
        if named:
            end = data.index(b"\n", pos)
            name = data[pos:end]
            pos = end + 1
        field = struct.unpack_from("<I", data, pos + 4)[0]
        size, kind, flags = field & 4095, (field >> 12) & 15, field >> 16
        pos += 28
        start = pos
        require(kind <= 7, f"Unknown DAT type {kind}")
        if not flags & 4:  # Class members have no serialized value.
            if kind == 3:
                for _ in range(size):
                    pos = data.index(b"\n", pos) + 1
            elif kind in (1, 2):
                pos += size * 4
            elif kind >= 4:
                pos += 4
        if kind in (5, 6, 7) and flags & 1 and not flags & 12:
            routines[int.from_bytes(data[start:pos], "little")] = name
        yield name, kind, flags, data[start:pos]
        pos += 4  # Parent symbol
    code_size = struct.unpack_from("<I", data, pos)[0]
    require(pos + 4 + code_size == len(data), "Invalid DAT bytecode size")


    if b"INIT_KMLIB" in routines.values():
        trace_calls(data[pos + 4:], routines)


def trace_calls(code, routines):
    # ZenKit DaedalusInstruction operand widths. No execution or DLL loading.
    offsets = sorted(routines)
    pc = 0
    while pc < len(code):
        op = code[pc]
        if op == 61:  # BL
            target = struct.unpack_from("<I", code, pc + 1)[0]
            name = routines.get(target, b"")
            if name == b"INIT_KMLIB" or name.startswith(b"KMLIB_INITIALIZE"):
                i = bisect.bisect_right(offsets, pc) - 1
                caller = routines[offsets[i]] if i >= 0 else b"?"
                print(f"BL 0x{pc:x}", caller.decode("ascii", "replace"), "->", name.decode())
        pc += 6 if op == 245 else 5 if op in (61, 62, 64, 65, 67, 75, 76, 80) else 1
    require(pc == len(code), "Truncated instruction")


def check(root):
    cfg = ConfigParser(interpolation=None)
    cfg.read(root / "System/TheChroniclesOfMyrtana.ini")
    require((root / "_work/Data/Scripts/_compiled").is_dir(), "Missing script directory")
    mods = cfg["FILES"]["VDF"].split()
    require(cfg["FILES"]["Game"].upper() == "GOTHIC", "Unexpected Game")
    index = defaultdict(list)
    paths = sorted((root / "Data").iterdir())
    require(set(mods) == {p.name for p in paths if p.suffix.lower() == ".mod"}, "MOD list mismatch")
    for path in paths:
        if path.suffix.lower() in (".mod", ".vdf"):
            for name, entry in entries(path):
                index[name].append(entry)

    def read(name, source):
        hits = index[name]
        require(len(hits) == 1 and hits[0][0].name == source, f"{name}: {hits}")
        path, pos, size, _ = hits[0]
        with path.open("rb") as stream:
            stream.seek(pos)
            return stream.read(size)

    ru = "KM_ScriptsRU.mod"
    ou = read(b"OU.BIN", ru)
    require(ou.startswith(b"ZenGin") and "Марвин".encode("cp1251") in ou, "Invalid RU OU.BIN")
    world = cfg["SETTINGS"]["World"].upper().encode()
    player = cfg["SETTINGS"]["Player"].upper().encode()
    require(any(e[0].name == "KM_Worlds.mod" for e in index[world]), "Missing world")
    for dat in (b"GOTHIC.DAT", b"MENU.DAT"):
        table = {}
        external = []
        for count, (name, kind, flags, value) in enumerate(symbols(read(dat, ru), {}), 1):
            if kind == 5 and flags & 8:
                external.append(name.decode("ascii"))
            if not name.startswith(b"\xff"):
                table[name] = (kind, value)
        print(dat.decode(), count, "symbols,", len(external), "external declarations")
        if dat == b"GOTHIC.DAT":
            require(table[player][0] == 7, "Missing player instance")
            for prefix in (b"STARTUP_", b"INIT_"):
                require(table[prefix + world[:-4]][0] == 5, "Missing world function")
            print(world.decode(), player.decode(), "Ikarus", int.from_bytes(
                table[b"IKARUS_VERSION"][1], "little"), table[b"LEGO_VERSION"][1].decode().strip())
            print("KmLib references:", *[n.decode() for n in table if n.startswith(b"KMLIB_") and b"." not in n])
        else:
            title = table[b"MENU_TEXT_MAINMENU_NEWGAME"][1].strip()
            require(title.decode("cp1251") == "Новая игра", "Unexpected menu language")
            print("CP1251:", title.decode("cp1251"))

    fonts = 0
    for key, hits in index.items():
        chosen = [h for h in hits if h[0].name == "KM_FontsRU.vdf"]
        if not chosen or not key.endswith((b".FNT", b"-C.TEX")):
            continue
        path, pos, size, stamp = chosen[0]
        require(all(h == chosen[0] or h[3] < stamp for h in hits), f"Font conflict: {key}")
        if key.endswith(b".FNT"):
            with path.open("rb") as stream:
                stream.seek(pos)
                data = stream.read(size).split(b"\n", 2)[2]
            require(struct.unpack_from("<I", data, 4)[0] == 256, f"Invalid font {key}")
            require(all(data[8+i] for i in title), f"Missing glyph widths in {key}")
            fonts += 1
    require(fonts == 8, "Unexpected RU font count")
    print(fonts, "RU fonts checked")


if __name__ == "__main__":
    check(Path(sys.argv[1] if len(sys.argv) > 1 else "work/native-ru"))
