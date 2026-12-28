"""Read non-interlaced, 8-bit RGB or RGBA screenshots from PPSSPP."""
from pathlib import Path
import struct
import zlib


def png_rgb(path):
    data = Path(path).read_bytes()
    if data[:8] != b'\x89PNG\r\n\x1a\n':
        raise ValueError(f"Invalid PNG signature in {path}")
    offset = 8
    compressed = bytearray()
    while offset < len(data):
        length, tag = struct.unpack_from(">I4s", data, offset)
        payload = data[offset + 8:offset + 8 + length]
        offset += length + 12
        if tag == b'IHDR':
            width, height, depth, color, compression, method, interlace = struct.unpack(">IIBBBBB", payload)
            if depth != 8 or color not in (2, 6) or compression or method or interlace:
                raise ValueError(f"Unsupported screenshot format in {path}")
        elif tag == b'IDAT':
            compressed.extend(payload)
        elif tag == b'IEND':
            break
    bpp = 3 if color == 2 else 4
    raw = zlib.decompress(compressed)
    stride = width * bpp
    if not width or not height or len(raw) != height * (stride + 1):
        raise ValueError(f"Invalid screenshot dimensions in {path}")
    rows = []
    previous = bytes(stride)
    for pos in range(0, len(raw), stride + 1):
        mode = raw[pos]
        row = bytearray(raw[pos + 1:pos + 1 + stride])
        if mode > 4:
            raise ValueError(f"Unknown PNG filter {mode}")
        if mode:
            for i in range(stride):
                left = row[i - bpp] if i >= bpp else 0
                up = previous[i]
                if mode == 4:
                    corner = previous[i - bpp] if i >= bpp else 0
                    a, b, c = abs(up - corner), abs(left - corner), abs(left + up - 2 * corner)
                    prediction = left if a <= b and a <= c else up if b <= c else corner
                else:
                    prediction = left if mode == 1 else up if mode == 2 else (left + up) // 2
                row[i] = (row[i] + prediction) & 255
        rows.append(bytes(row))
        previous = row
    return width, height, bpp, rows
