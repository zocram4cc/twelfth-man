#!/usr/bin/env python3
"""Add stadiums to PES 2017's stadium list.

    stadium_slots.py list DIR
    stadium_slots.py add DIR 61 "Stadium name" [62 "Another" ...]

DIR holds the newest copies of these files, as extracted from the download cpk that has them
(they must not be compressed):

    common/etc/data_st_list.bin                          u32 count, then the ids that are installed
    common/etc/pesdb/Stadium.bin                         272 bytes a row, sorted by id
    common/etc/pesdb/StadiumOrder.bin                    place in the menu
    common/etc/pesdb/StadiumOrderInConfederation.bin     the same, once per region

They are looked up by name anywhere below DIR and written back in place. All four are needed: a
stadium that is missing from data_st_list.bin never shows up. The game has room for 40 stadiums
with ids up to 63; [limits] enabled=1 in 4cc.ini makes that 255 stadiums with ids up to 255.
The model files go in stNNN folders as for any other stadium; one that is listed but has no files
makes the match load forever.
"""
import struct
import sys
from pathlib import Path

NAMES = "data_st_list.bin", "Stadium.bin", "StadiumOrder.bin", "StadiumOrderInConfederation.bin"
ROW = 272
NAME_EN, NAME, KEY = 8, 129, 250  # offsets of the texts in a row
MAX_ID = 255  # the menu passes the id on as one byte
PLAIN_ID, PLAIN_STADIUMS = 63, 40  # without the DLL: 6 bits in the menu order, an array of 40


def split(data, size):
    if len(data) % size:
        raise ValueError(f"size {len(data)} is not a multiple of {size}: compressed or a different version")
    return [data[i : i + size] for i in range(0, len(data), size)]


def row_id(row):
    return struct.unpack_from("<I", row, 4)[0]


def text(value, size):
    raw = value.encode()
    if len(raw) >= size:
        raise ValueError(f"name too long: {value!r}")
    return raw.ljust(size, b"\0")


def add(tables, new):
    """tables: the four files in NAMES order; new: [(id, name)]. Returns the four new files."""
    installed, stadiums, order, regions = tables
    ids = list(struct.unpack(f"<{len(installed) // 4}I", installed))[1:]
    rows = split(stadiums, ROW)
    order_ids = [struct.unpack_from("<H", r, 2)[0] for r in split(order, 8)]
    if len(split(regions, 8)) % len(order_ids):
        raise ValueError("the two order files do not belong together")
    regions = split(regions, 8 * len(order_ids))
    for number, name in new:
        if not 0 < number <= MAX_ID:
            raise ValueError(f"id {number} is not in 1..{MAX_ID}")
        if number in ids or number in order_ids or number in map(row_id, rows):
            raise ValueError(f"id {number} is taken")
        rows.append(
            struct.pack("<II", 0, number)
            + text(name, NAME - NAME_EN)
            + text(name, KEY - NAME)
            + text(f"EXTRA_STADIUM_{number}", ROW - KEY)
        )
        ids.append(number)
        order_ids.append(number)
    rows.sort(key=row_id)
    ids.sort()
    out_regions, place = b"", 0
    for region in regions:
        old = [struct.unpack_from("<H", r)[0] for r in split(region, 8)]
        for i, number in enumerate(old + [n for n, _ in new], 1):
            place += 1
            out_regions += struct.pack("<HHBBH", number, place, region[4], i, 0)
    return (
        struct.pack(f"<{len(ids) + 1}I", len(ids), *ids),
        b"".join(rows),
        b"".join(struct.pack("<HHI", i, n, i) for i, n in enumerate(order_ids, 1)),
        out_regions,
    )


def main(argv):
    if len(argv) < 2 or argv[0] not in ("list", "add") or (argv[0] == "add" and (len(argv) < 4 or len(argv) % 2)):
        sys.exit(__doc__)
    paths = []
    for name in NAMES:
        found = list(Path(argv[1]).rglob(name))
        if len(found) != 1:
            sys.exit(f"{name}: need exactly one below {argv[1]}, found {len(found)}")
        paths.append(found[0])
    tables = [p.read_bytes() for p in paths]
    if argv[0] == "add":
        tables = add(tables, [(int(n), name) for n, name in zip(argv[2::2], argv[3::2])])
        for path, data in zip(paths, tables):
            path.write_bytes(data)
    ids = struct.unpack(f"<{len(tables[0]) // 4}I", tables[0])[1:]
    if len(ids) > PLAIN_STADIUMS or max(ids) > PLAIN_ID:
        print("These need [limits] enabled=1 in 4cc.ini.", file=sys.stderr)
    for row in split(tables[1], ROW):
        shown = "" if row_id(row) in ids else "  (not in data_st_list.bin: hidden)"
        print(f"{row_id(row):3} {row[NAME_EN:NAME].split(bytes(1))[0].decode()}{shown}")


if __name__ == "__main__":
    main(sys.argv[1:])
