"""Portable PBO writer."""
from hashlib import sha1
from struct import pack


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
