#!/usr/bin/env python3
"""Which cutscene PES 2017 plays when: event tables and scene files to and from JSON.

    cutscenes.py export table_end.bin table_end.json
    cutscenes.py import table_end.bin table_end.json new.bin     (table_end.bin is the original)
    cutscenes.py unpack end_trophy_01_fx.fdc DIR
    cutscenes.py pack   DIR new.fdc
    cutscenes.py check  FILE...                                  (round trip, changes nothing)

The tables are common/demo/fixdemo/<kind>/table_<kind>.bin (ent, foul, goal, pk, change, timeup,
end, result, mode, menu). A match event names a list of scenes, played one after the other. A scene
has one or more cuts and the game picks one whose conditions fit. A cut is up to 8 .fdc files played
together: camera, players, effects, crowd.

In the JSON you can change
  events:  which scenes an event plays, in which order (same number of scenes as before)
  cuts:    which .fdc files a cut plays; reuse any name from the same cut_data folder
The game reads the tables while it starts, before the download cpks: an edited table has to replace
the one in Data/dt12_win.cpk. Keep the first scenes of an event as they are; an event that opens
with a trophy scene never starts.

The codes are the ones in 4cc.log: 0x70015 is row 0x15 of table 7 (end), END_USC.

An .fdc is a plain container. unpack writes its parts as numbered files and an index.json with
their names; pack puts them back together. The .gani files a scene names are in
common/demo/anime/FoxAnim/FixDemo/Animations/, see gani.py.
"""
import json
import struct
import sys
from pathlib import Path

FILES = 8  # .fdc files per cut


# ---------------------------------------------------------------- event tables
# Pools of floats, strings, (unused), ints, shorts, bytes and text; strings are stored by their end.
def read_table(data):
    counts, starts = struct.unpack_from("<7I", data), struct.unpack_from("<7I", data, 28)
    nf, ns, nx, ni, nh, nb, nt = counts
    of, os_, ox, oi, oh, ob, ot = starts
    if nx or ot + nt != len(data) or os_ != 56 or of != os_ + 4 * ns or oi != of + 4 * nf:
        raise ValueError("not a cutscene table (still compressed?)")
    ends = struct.unpack_from(f"<{ns}I", data, os_)
    raw = data[ot:]
    strings = [raw[a:b] for a, b in zip((0,) + ends, ends)]
    ints = list(struct.unpack_from(f"<{ni}I", data, oi))
    shorts = struct.unpack_from(f"<{nh}H", data, oh)
    scenes = shorts[0]
    cuts = shorts[2 * scenes + 1]
    at = 0
    for i in range(scenes):  # (first cut, number of cuts) per scene, back to back
        if shorts[1 + 2 * i] != at:
            raise ValueError("table does not hold together")
        at += shorts[2 + 2 * i]
    if at != cuts or len(strings) < scenes + FILES * cuts or len(ints) < 2 * cuts:
        raise ValueError("table does not hold together")
    return strings, ints, scenes, cuts, shorts


def sequences(ints, first):
    """Positions of the scene codes of each event; a zero ends an event."""
    out, now = [], []
    for at in range(first, len(ints), 2):
        if ints[at]:
            now.append(at)
        else:
            out.append(now)
            now = []
    return out


def event_lists(strings, ints, scenes, cuts):
    """The event lists are the last ones, one per event name."""
    names = strings[scenes + FILES * cuts :]
    lists = sequences(ints, 2 * cuts)
    if len(lists) < len(names):
        raise ValueError("fewer event lists than events")
    lists = lists[len(lists) - len(names) :]
    kinds = {ints[at] >> 16 for one in lists for at in one}
    if len(kinds) > 1 or any(not 0 < ints[at] & 0xFFFF <= scenes for one in lists for at in one):
        raise ValueError("event lists do not match the scenes")
    return names, lists, kinds.pop() if kinds else 0


def text(raw):
    return raw.rstrip(b"\0").decode("ascii")


def export_table(data):
    strings, ints, scenes, cuts, shorts = read_table(data)
    names, lists, kind = event_lists(strings, ints, scenes, cuts)
    out_scenes = []
    for i in range(scenes):
        start, count = shorts[1 + 2 * i : 3 + 2 * i]
        rows = [[text(s) for s in strings[scenes + FILES * c : scenes + FILES * (c + 1)]] for c in range(start, start + count)]
        out_scenes.append({"code": hex(kind << 16 | i + 1), "name": text(strings[i]), "cuts": rows})
    return {
        "events": [
            {"code": hex(kind << 16 | i + 1), "name": text(name), "scenes": [text(strings[(ints[a] & 0xFFFF) - 1]) for a in one]}
            for i, (name, one) in enumerate(zip(names, lists))
        ],
        "scenes": out_scenes,
    }


def import_table(data, wanted):
    strings, ints, scenes, cuts, shorts = read_table(data)
    names, lists, kind = event_lists(strings, ints, scenes, cuts)
    before = export_table(data)
    rows = {}
    for i in range(scenes):
        rows.setdefault(text(strings[i]), i + 1)
    if len(wanted["events"]) != len(names) or [len(s["cuts"]) for s in wanted["scenes"]] != [len(s["cuts"]) for s in before["scenes"]]:
        raise ValueError("the number of events, scenes and cuts must stay the same")
    for new, old, one in zip(wanted["events"], before["events"], lists):
        if len(new["scenes"]) != len(one):
            raise ValueError(f"{old['name']}: needs {len(one)} scenes, got {len(new['scenes'])}")
        for at, name, was in zip(one, new["scenes"], old["scenes"]):
            if name == was:
                continue
            if name not in rows:
                raise ValueError(f"{old['name']}: no scene named {name} in this table")
            ints[at] = kind << 16 | rows[name]
    at = scenes
    for new, old in zip(wanted["scenes"], before["scenes"]):
        for cut, was in zip(new["cuts"], old["cuts"]):
            if len(cut) != FILES:
                raise ValueError(f"{old['name']}: a cut has {FILES} file names, unused ones empty")
            for name, name_was in zip(cut, was):
                if name != name_was:
                    if name and not name.endswith(".fdc"):
                        raise ValueError(f"{old['name']}: {name} is not an .fdc file")
                    strings[at] = name.encode("ascii")
                at += 1
    ends, size = [], 0
    for s in strings:
        size += len(s)
        ends.append(size)
    head = bytearray(data[: struct.unpack_from("<I", data, 52)[0]])
    struct.pack_into("<I", head, 24, size)
    struct.pack_into(f"<{len(ends)}I", head, 56, *ends)
    struct.pack_into(f"<{len(ints)}I", head, struct.unpack_from("<I", data, 40)[0], *ints)
    return bytes(head) + b"".join(strings)


# ---------------------------------------------------------------- scene files
def unpack_fdc(data):
    count = struct.unpack_from("<I", data)[0]
    if not 0 < count < 10000 or 4 + 12 * count > len(data):
        raise ValueError("not an .fdc file (still compressed?)")
    parts = []
    for i in range(count):
        at, size, name = struct.unpack_from("<3I", data, 4 + 12 * i)
        if at + size > len(data) or name >= len(data):
            raise ValueError("part lies outside the file")
        parts.append((data[name : data.index(b"\0", name)].decode("ascii"), data[at : at + size]))
    return parts


def pack_fdc(parts):
    at = 4 + 12 * len(parts)
    name_at = at + sum(len(d) for _, d in parts)
    entries, names = b"", b""
    for name, data in parts:
        entries += struct.pack("<3I", at, len(data), name_at + len(names))
        names += name.encode("ascii") + b"\0"
        at += len(data)
    return struct.pack("<I", len(parts)) + entries + b"".join(d for _, d in parts) + names


def round_trip(data):
    try:
        read_table(data)
    except (ValueError, struct.error, IndexError):
        return pack_fdc(unpack_fdc(data)) == data
    return import_table(data, json.loads(json.dumps(export_table(data)))) == data


def main(argv):
    if len(argv) == 3 and argv[0] == "export":
        Path(argv[2]).write_text(json.dumps(export_table(Path(argv[1]).read_bytes()), indent=1))
    elif len(argv) == 4 and argv[0] == "import":
        Path(argv[3]).write_bytes(import_table(Path(argv[1]).read_bytes(), json.loads(Path(argv[2]).read_text())))
    elif len(argv) == 3 and argv[0] == "unpack":
        out = Path(argv[2])
        out.mkdir(parents=True, exist_ok=True)
        index = []
        for i, (name, data) in enumerate(unpack_fdc(Path(argv[1]).read_bytes())):
            file = f"{i:03}_{name.rsplit('/', 1)[-1]}"
            (out / file).write_bytes(data)
            index.append({"file": file, "name": name})
        (out / "index.json").write_text(json.dumps(index, indent=1))
    elif len(argv) == 3 and argv[0] == "pack":
        index = json.loads((Path(argv[1]) / "index.json").read_text())
        Path(argv[2]).write_bytes(pack_fdc([(p["name"], (Path(argv[1]) / p["file"]).read_bytes()) for p in index]))
    elif len(argv) > 1 and argv[0] == "check":
        bad = [f for f in argv[1:] if not round_trip(Path(f).read_bytes())]
        print("\n".join(f"differs: {f}" for f in bad) or f"{len(argv) - 1} ok")
        sys.exit(bool(bad))
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv[1:])
