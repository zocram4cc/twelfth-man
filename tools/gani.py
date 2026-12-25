"""PES 2017 cutscene animations (.gani, Fox Engine) to and from JSON.

    gani.py export scene.gani scene.json
    gani.py import scene.gani scene.json new.gani      (scene.gani is the unedited original)
    gani.py check  scene.gani...                       (round trip, changes nothing)

The JSON holds every track as [frame, value] keys: rotations are quaternions x, y, z, w.
Tracks left alone in the JSON are copied from the original byte for byte; edited ones are
encoded again at their original precision.

Layout: a FoxData header, a MOTION node, then units (bones) of segments (tracks). A segment is a
first value, then pairs of an 8-bit frame step and a value until the last frame. Rotations are
bit-packed with no padding between keys: half angle, two axis parts, three signs.
"""
import json
import math
import struct
import sys

VERSION, MOTION = 201106130, 0x08908348
KINDS = {0: ("quat", 4), 1: ("float", 1), 2: ("vector2", 2), 3: ("vector3", 3), 4: ("vector4", 4),
         5: ("quat_diff", 4), 6: ("vector_diff", 3)}
STATIC = 4


class Bits:
    """Little-endian bit stream over bytes."""

    def __init__(self, data=b"", at=0):
        self.data, self.at, self.value, self.size = data, at * 8, 0, 0

    def get(self, n):
        first, end = self.at // 8, (self.at + n + 7) // 8
        if end > len(self.data):
            raise ValueError("track runs past the end of the file")
        v = int.from_bytes(self.data[first:end], "little") >> (self.at % 8) & ((1 << n) - 1)
        self.at += n
        return v

    def put(self, v, n):
        self.value |= (v & ((1 << n) - 1)) << self.size
        self.size += n

    def bytes(self):
        return self.value.to_bytes((self.size + 7) // 8, "little")


def get_value(b, kind, bits):
    if kind in (0, 5):
        top = (1 << bits) - 1
        half = b.get(bits) / top * math.pi / 2
        x, y = b.get(bits) / top, b.get(bits) / top
        axis = [x, y, 1 - x - y]
        size = math.sqrt(sum(a * a for a in axis))
        axis = [-a if b.get(1) else a for a in axis]
        return [math.sin(half) * a / size for a in axis] + [math.cos(half)]
    n = KINDS[kind][1]
    if bits == 32:
        return [struct.unpack("<f", b.get(32).to_bytes(4, "little"))[0] for _ in range(n)]
    out = []
    for _ in range(n):
        h = b.get(16)                       # a standard half float, 128 times larger, with no infinity
        exp, mant = h >> 10 & 31, h & 1023
        v = 0.0 if not exp else math.ldexp(1024 + mant, exp - 18)
        out.append(-v if h >> 15 else v)
    return out


def put_value(b, v, kind, bits):
    if kind in (0, 5):
        size = math.sqrt(sum(c * c for c in v)) or 1.0
        x, y, z, w = (c / size for c in v)
        if w < 0:
            x, y, z, w = -x, -y, -z, -w
        top, total = (1 << bits) - 1, abs(x) + abs(y) + abs(z)
        b.put(round(math.acos(min(w, 1.0)) / (math.pi / 2) * top), bits)
        px = round(abs(x) / total * top) if total else 0
        py = min(round(abs(y) / total * top), top - px) if total else 0
        for part, n in ((px, bits), (py, bits), (x < 0, 1), (y < 0, 1), (z < 0, 1)):
            b.put(int(part), n)
        return
    for c in v:
        if bits == 32:
            b.put(int.from_bytes(struct.pack("<f", c), "little"), 32)
            continue
        mant, exp = math.frexp(abs(c))      # c = mant * 2**exp, mant in [0.5, 1)
        m = round(mant * 2048)
        if m == 2048:
            m, exp = 1024, exp + 1
        e = exp + 7
        h = 0 if not c or e < 1 else 0x7fff if e > 31 else e << 10 | m - 1024
        b.put(h | (0x8000 if c < 0 else 0), 16)


def segments(d):
    """(clip info, [(bone hash, unit flags, kind, bits, offset of the track, offset of its entry)])"""
    version, node = struct.unpack_from("<II", d)
    name, = struct.unpack_from("<I", d, node)
    if version != VERSION or name != MOTION:
        raise ValueError("not a Fox Engine MOTION file")
    child = node + struct.unpack_from("<i", d, node + 24)[0]
    base = child + struct.unpack_from("<i", d, child + 12)[0]
    units, count, _, _, _, frames, rate = struct.unpack_from("<IIHBBII", d, base)
    out = []
    for i in range(units):
        u = base + struct.unpack_from("<I", d, base + 20 + 4 * i)[0]
        bone, n, flags = struct.unpack_from("<IBB", d, u)
        for e in range(u + 8, u + 8 + 8 * n, 8):
            offset, _, kind, bits = struct.unpack_from("<ihBB", d, e)
            out.append((bone, flags, kind & 15, bits, e + offset, e))
    if len(out) != count:
        raise ValueError(f"{len(out)} tracks found, the header says {count}")
    return {"frames": frames, "rate": rate}, out


def decode(d, at, kind, bits, flags, frames):
    b = Bits(d, at)
    keys, t = [[0, get_value(b, kind, bits)]], 0
    while not flags & STATIC and t < frames:
        step = b.get(8)
        if not step:
            raise ValueError("zero frame step")
        t += step
        keys.append([t, get_value(b, kind, bits)])
    return keys, (b.at + 7) // 8 - at


def encode(keys, kind, bits, flags, frames):
    if keys[0][0] != 0 or (not flags & STATIC and keys[-1][0] != frames) or (flags & STATIC and len(keys) > 1):
        raise ValueError(f"keys must start at 0 and end at {frames}; a static track has one key")
    b, last = Bits(), 0
    for t, v in keys:
        if len(v) != KINDS[kind][1] or not all(map(math.isfinite, v)):
            raise ValueError(f"bad value at frame {t}")
        if t:
            if not 1 <= t - last <= 255:
                raise ValueError(f"frame {t} is {t - last} after the previous key (1 to 255 allowed)")
            b.put(t - last, 8)
        put_value(b, v, kind, bits)
        last = t
    return b.bytes()


def export(d):
    info, segs = segments(d)
    tracks = [{"bone": f"{bone:08x}", "type": KINDS[kind][0], "static": bool(flags & STATIC),
               "keys": decode(d, at, kind, bits, flags, info["frames"])[0]}
              for bone, flags, kind, bits, at, _ in segs]
    return {**info, "tracks": tracks}


def rebuild(d, edited):
    """The original file with the edited tracks replaced: in place if they fit, else at the end."""
    info, segs = segments(d)
    was = export(d)
    if len(edited["tracks"]) != len(segs) or edited["frames"] != info["frames"]:
        raise ValueError("the track count and clip length must stay as in the original")
    out = bytearray(d)
    for (_, flags, kind, bits, at, entry), old, new in zip(segs, was["tracks"], edited["tracks"]):
        if old["keys"] == new["keys"]:
            continue
        room, data = decode(d, at, kind, bits, flags, info["frames"])[1], encode(new["keys"], kind, bits, flags, info["frames"])
        if len(data) > room:
            out += bytes(-len(out) % 16)
            struct.pack_into("<i", out, entry, len(out) - entry)
            at = len(out)
            out += data
        else:
            out[at:at + room] = data + bytes(room - len(data))
    if len(out) != len(d):
        out += bytes(-len(out) % 16)
        struct.pack_into("<I", out, 8, len(out))
        node = struct.unpack_from("<I", out, 4)[0]
        child = node + struct.unpack_from("<i", out, node + 24)[0]
        start = child + struct.unpack_from("<i", out, child + 12)[0]
        struct.pack_into("<I", out, child + 16, len(out) - start)
    return bytes(out)


def angle(a, b):
    dot = abs(sum(x * y for x, y in zip(a, b)))
    return math.degrees(2 * math.acos(min(dot, 1.0)))


def check(d):
    """Worst rotation error (degrees) and position error after decoding, encoding and decoding again."""
    if rebuild(d, export(d)) != d:
        raise ValueError("an unedited round trip changed the file")
    info, segs = segments(d)
    turn = move = 0.0
    for _, flags, kind, bits, at, _ in segs:
        keys, _ = decode(d, at, kind, bits, flags, info["frames"])
        again, _ = decode(encode(keys, kind, bits, flags, info["frames"]), 0, kind, bits, flags, info["frames"])
        for (_, a), (_, b) in zip(keys, again):
            if kind in (0, 5):
                turn = max(turn, angle(a, b))
            else:
                move = max(move, *(abs(x - y) for x, y in zip(a, b)))
    return turn, move


def main(argv):
    if len(argv) == 4 and argv[1] == "export":
        with open(argv[2], "rb") as f, open(argv[3], "w") as o:
            json.dump(export(f.read()), o, indent=1)
    elif len(argv) == 5 and argv[1] == "import":
        with open(argv[2], "rb") as f, open(argv[3]) as j:
            new = rebuild(f.read(), json.load(j))
        with open(argv[4], "wb") as o:
            o.write(new)
    elif len(argv) > 2 and argv[1] == "check":
        for path in argv[2:]:
            with open(path, "rb") as f:
                print(path, "rotation error %.4f deg, position error %g" % check(f.read()))
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv)
