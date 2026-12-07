#!/usr/bin/env python3
"""Draws port/diablo.png: a soulstone on the home screen's tile.

No image library on a fresh checkout, so the PNG is written by hand.
Run from anywhere: the output lands next to this script's parent.
"""
import struct
import zlib
from pathlib import Path

SIZE = 128
SCALE = 4  # supersampling, for a clean diamond edge


def colour_at(x, y):
    """RGBA of the stone at a point in the 0..1 box."""
    # A tall diamond, centred, a little above the middle.
    cx, cy = 0.5, 0.47
    dx, dy = abs(x - cx), abs(y - cy) * 0.78
    edge = dx + dy

    if edge > 0.40:
        return (0, 0, 0, 0)
    if edge > 0.365:
        return (196, 154, 96, 255)  # the setting's gold rim
    if edge > 0.345:
        return (24, 12, 10, 255)  # dark gap between rim and stone

    # The stone: darker at the bottom, a glint up and to the left.
    glow = max(0.0, 1.0 - ((x - 0.44) ** 2 + (y - 0.36) ** 2) ** 0.5 * 4.2)
    base = 0.35 + 0.55 * (1.0 - (y - 0.2) / 0.6)
    r = int(min(255, 120 * base + 150 * glow))
    g = int(min(255, 20 * base + 90 * glow))
    b = int(min(255, 18 * base + 70 * glow))
    return (r, g, b, 255)


def main():
    out = Path(__file__).resolve().parent.parent / "port" / "diablo.png"
    rows = []
    for py in range(SIZE):
        row = bytearray()
        for px in range(SIZE):
            r = g = b = a = 0
            for sy in range(SCALE):
                for sx in range(SCALE):
                    x = (px + (sx + 0.5) / SCALE) / SIZE
                    y = (py + (sy + 0.5) / SCALE) / SIZE
                    cr, cg, cb, ca = colour_at(x, y)
                    r += cr * ca
                    g += cg * ca
                    b += cb * ca
                    a += ca
            n = SCALE * SCALE
            row += bytes((r // max(a, 1), g // max(a, 1), b // max(a, 1), a // n))
        rows.append(b"\x00" + bytes(row))

    def chunk(tag, data):
        return (struct.pack(">I", len(data)) + tag + data
                + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF))

    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", SIZE, SIZE, 8, 6, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(b"".join(rows), 9))
    png += chunk(b"IEND", b"")
    out.write_bytes(png)
    print(f"wrote {out} ({len(png)} bytes)")


if __name__ == "__main__":
    main()
