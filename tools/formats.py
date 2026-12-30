"""Small, deterministic writers for the formats used by Sirocco only."""
from hashlib import sha1
from struct import pack
import zlib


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


def block(data):
    """DayZ stores small arrays raw. Use one LZO1X literal run for large ones."""
    if len(data) < 1024:
        return data
    zeros, tail = divmod(len(data) - 19, 255)
    return bytes(zeros + 1) + bytes([tail + 1]) + data + b"\x11\0\0"


def world(n, cell, heights):
    """OPRW 32. One ground material, no roads or baked entities."""
    if n != 512 or cell != 2 or len(heights) != n*n:
        raise ValueError("Sirocco uses 512 x 512 cells at 2 m")
    layers = n // 8
    data = bytearray(pack("<4sI4sB5If", b"OPRW", 32, b"0FNE", 1, 0,
                          layers, layers, n, n, 8 * cell))
    # Uniform quadtree leaves for dry land, ambience and material index 1.
    data += pack("<BHH", 0, 0, 0) + bytes(5) + u32(0) + pack("<BHH", 0, 1, 1)
    tiles = (n // 64)**2
    # Every 64x64 tile has data. Both four-bit surface slots select gravel.
    surface = pack("<4s7I", b"ENFI", 1, n, n, 0x867F0406, tiles, 0, 0)
    surface += b"\xff" * (tiles + tiles//8) + b"\x11" * (n*n//2)
    data += u32(len(surface)) + block(surface)
    data += block(pack(f"<{n*n}f", *heights))
    data += u32(2) + b"\0\0dsg\\sirocco\\data\\p_000-000_l00.rvmat\0\0"
    data += u32(0) * 2                  # models and classed models
    data += bytes(9) * 2                # empty object and map-info indices
    data += block(bytes(layers**2)) + block(bytes(n*n))
    roads = bytes(4 * layers**2)
    return bytes(data) + u32(0) + u32(len(roads)) + roads


def png(n, pixels):
    def chunk(tag, data):
        return pack(">I", len(data)) + tag + data + pack(">I", zlib.crc32(tag + data))
    data = b"".join(b"\0" + pixels[i:i+3*n] for i in range(0, len(pixels), 3*n))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", pack(">IIBBBBB", n, n, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(data)) + chunk(b"IEND", b""))


def paa(n, pixels):
    """Opaque DXT1 with one colour per 4x4 block, down to the 4px mip."""
    if n < 4 or n & (n-1) or len(pixels) != n*n*3:
        raise ValueError("Expected square power-of-two RGB raster")
    def tag(key, body):
        return b"GGAT" + key[::-1] + u32(len(body)) + body
    mean = bytes(sum(pixels[c::3]) // (n*n) for c in (2, 1, 0)) + b"\xff"
    header = b"\x01\xff" + tag(b"AVGC", mean) + tag(b"MAXC", b"\xff"*4)
    base = len(header) + 12 + 64 + 2
    offsets = []
    mips = bytearray()
    while n >= 4:
        offsets.append(base + len(mips))
        mips += pack("<HH", n, n) + (n*n//2).to_bytes(3, "little")
        reduced = bytearray()
        for y in range(0, n, 4):
            for x in range(0, n, 4):
                i = (y*n+x)*3
                square = b"".join(pixels[j:j+12] for j in range(i, i+12*n, 3*n))
                r, g, b = (sum(square[c::3])//16 for c in range(3))
                color = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
                mips += pack("<HHI", color, 0, 0)
        if n > 4:
            for y in range(0, n, 2):
                for x in range(0, n, 2):
                    i = (y*n+x)*3
                    j = i+3*n
                    for c in range(3):
                        reduced.append((pixels[i+c]+pixels[i+c+3]+pixels[j+c]+pixels[j+c+3])//4)
        n //= 2
        pixels = reduced
    table = b"".join(map(u32, offsets)).ljust(64, b"\0")
    return header + tag(b"OFFS", table) + bytes(2) + mips + bytes(6)
