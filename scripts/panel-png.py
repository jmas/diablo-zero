#!/usr/bin/env python3
"""Turns the panel's framebuffer into a PNG.

    scripts/panel-png.py <raw 320x170 RGB565> <out.png> [scale]
"""
import struct
import sys
import zlib

WIDTH, HEIGHT = 320, 170


def read_raw(path):
    with open(path, "rb") as f:
        data = f.read()
    if len(data) < WIDTH * HEIGHT * 2:
        raise SystemExit(f"{path}: {len(data)} bytes, {WIDTH * HEIGHT * 2} wanted")
    return data


def main():
    src, dst = sys.argv[1], sys.argv[2]
    scale = int(sys.argv[3]) if len(sys.argv) > 3 else 2
    data = read_raw(src)

    rows = []
    for y in range(HEIGHT):
        row = bytearray([0])
        for x in range(WIDTH):
            lo, hi = data[(y * WIDTH + x) * 2], data[(y * WIDTH + x) * 2 + 1]
            pixel = lo | (hi << 8)
            r = (pixel >> 11) & 0x1F
            g = (pixel >> 5) & 0x3F
            b = pixel & 0x1F
            rgb = bytes(((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2)))
            row += rgb * scale
        rows.extend([bytes(row)] * scale)

    def chunk(tag, body):
        return (struct.pack(">I", len(body)) + tag + body
                + struct.pack(">I", zlib.crc32(tag + body) & 0xFFFFFFFF))

    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", WIDTH * scale, HEIGHT * scale, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(b"".join(rows), 6))
    png += chunk(b"IEND", b"")
    with open(dst, "wb") as f:
        f.write(png)


if __name__ == "__main__":
    main()
