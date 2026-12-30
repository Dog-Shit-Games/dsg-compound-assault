"""Small, deterministic writers for the formats used by Sirocco only."""
from hashlib import sha1
from struct import pack


def u32(value):
    return pack("<I", value)


def pbo(prefix, files):
    """Uncompressed extensions header, file directory, bodies, trailing digest."""
    def record(name, kind, length):
        return name.encode("ascii") + b"\0" + pack("<5I", kind, 0, 0, 0, length)

    header = bytearray(record("", 0x56657273, 0))
    header += b"prefix\0" + prefix.encode("ascii") + b"\0\0"
    payload = bytearray()
    for name, data in sorted(files.items()):
        header += record(name.replace("/", "\\"), 0, len(data))
        payload += data
    body = bytes(header + record("", 0, 0) + payload)
    return body + b"\0" + sha1(body).digest()


def editable_world(n, cell, heights, materials):
    """Terrain Builder's 8WVR exchange format. Binarize owns runtime OPRW output."""
    if n != 512 or cell != 2 or heights.shape != (n, n) or heights.dtype.str != "<f4":
        raise ValueError("Sirocco uses 512 x 512 little-endian floats at 2 m")
    if len(set(materials)) != 25 or len(materials) != 25:
        raise ValueError("Expected the complete 5 by 5 material grid")
    # 8 m texture cells, 30 cells per tile. World rows start at the south.
    cells = n // 4
    header = pack("<4s4If", b"8WVR", cells, cells, n, n, 4*cell)
    grid = b"".join(pack("<H", 1 + (x//30)*5 + (cells-1-y)//30)
                    for y in range(cells) for x in range(cells))
    table = bytearray(u32(len(materials)+1) + u32(0))
    for name in materials:
        path = name.encode("ascii")
        table += u32(len(path)) + path + u32(0)
    # Empty object list with a NaN transform sentinel. Mission owns the objects.
    end = u32(0x7fc87f88)*12 + u32(0) + u32(0)
    return header + heights.tobytes() + grid + table + end
