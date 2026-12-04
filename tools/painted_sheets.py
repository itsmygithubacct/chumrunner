"""Read normalized, filter-zero RGB(A) PNG art and pack its cells."""

from pathlib import Path
import struct
import zlib

SOURCE = Path(__file__).resolve().parents[1] / "assets/graphics/source"


def read_sheet(path, width, height, channels):
    data = (SOURCE / path).read_bytes()
    expected_type = {3: 2, 4: 6}[channels]
    header = struct.pack(">IIBBBBB", width, height, 8, expected_type, 0, 0, 0)
    if data[:8] != b"\x89PNG\r\n\x1a\n" or data[16:29] != header:
        raise ValueError(f"unexpected dimensions or pixel format in {path}")
    pos = 8
    compressed = bytearray()
    while pos < len(data):
        size, kind = struct.unpack_from(">I4s", data, pos)
        if kind == b"IDAT":
            compressed.extend(data[pos + 8:pos + 8 + size])
        pos += size + 12
    raw = zlib.decompress(compressed)
    stride = width * channels + 1
    if len(raw) != height * stride or any(raw[::stride]):
        raise ValueError(f"expected unfiltered PNG scanlines in {path}")
    return b"".join(raw[i + 1:i + stride] for i in range(0, len(raw), stride))


def pack_rows(folder, labels, width, height, channels=4):
    return b"".join(read_sheet(f"{folder}/{name}.png", width, height, channels)
                    for name in labels)
