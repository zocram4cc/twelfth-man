#!/usr/bin/env python3
"""Let PES2017.exe use more than 2 GB of memory (up to 4 GB on 64-bit Windows).

    large_address.py PES2017.exe on|off

Changes one bit in the file header, "large address aware". Windows reads it before any DLL is
loaded, so 4cc.ini cannot do this. "off" restores the original byte.
"""
import struct
import sys

LARGE_ADDRESS_AWARE = 0x20


def flags_offset(head):
    pe = struct.unpack_from("<I", head, 0x3C)[0] if head[:2] == b"MZ" and len(head) >= 0x40 else len(head)
    if head[pe : pe + 4] != b"PE\0\0" or len(head) < pe + 24:
        raise ValueError("not a Windows program")
    if struct.unpack_from("<H", head, pe + 4)[0] != 0x14C:
        raise ValueError("not a 32-bit program")
    return pe + 22


def main(argv):
    if len(argv) != 3 or argv[2] not in ("on", "off"):
        sys.exit(__doc__)
    with open(argv[1], "r+b") as f:
        head = f.read(4096)
        try:
            at = flags_offset(head)
        except ValueError as e:
            sys.exit(f"{argv[1]}: {e}")
        old = struct.unpack_from("<H", head, at)[0]
        new = old | LARGE_ADDRESS_AWARE if argv[2] == "on" else old & ~LARGE_ADDRESS_AWARE
        if new != old:
            f.seek(at)
            f.write(struct.pack("<H", new))
    print(f"flags {old:#x} -> {new:#x}")


if __name__ == "__main__":
    main(sys.argv)
