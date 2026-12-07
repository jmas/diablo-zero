#!/usr/bin/env python3
"""Turns a picture of the Diablo mark into the app's icon.

    scripts/icon-from-source.py SOURCE.jpg port/diablo.png [size]

The source was pasted with its transparency flattened onto a white and
grey checkerboard, so the checker is cut away from the border inwards and
everything inside the mark stays as it is. The mark is then centred on a
square canvas, which is the one thing that keeps it undistorted: the
picture is 900x939, and stretching that to a square would not be.

A PNG is written here rather than a JPG because the icon needs the alpha
back.
"""
import struct
import sys
import zlib
from collections import deque
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from pngread import read_png  # noqa: E402


def load(path):
    """RGB rows of a PNG, via sips when the source is a JPG."""
    import subprocess

    src = Path(path)
    if src.suffix.lower() not in (".png",):
        tmp = src.with_suffix(".png")
        subprocess.run(["sips", "-s", "format", "png", str(src), "--out", str(tmp)],
                       check=True, stdout=subprocess.DEVNULL)
        src = tmp
    w, h, bpp, rows = read_png(str(src))
    assert bpp == 3 or bpp == 4, f"{bpp} bytes a pixel"
    return w, h, bpp, rows


def is_checker(row, x, bpp):
    r, g, b = row[x * bpp], row[x * bpp + 1], row[x * bpp + 2]
    return r >= 236 and g >= 236 and b >= 236 and abs(r - g) < 6 and abs(g - b) < 6


def cut_background(w, h, bpp, rows):
    """True where the pixel is the checkerboard, walked in from the border."""
    seen = bytearray(w * h)
    queue = deque()
    for x in range(w):
        for y in (0, h - 1):
            if is_checker(rows[y], x, bpp) and not seen[y * w + x]:
                seen[y * w + x] = 1
                queue.append((x, y))
    for y in range(h):
        for x in (0, w - 1):
            if is_checker(rows[y], x, bpp) and not seen[y * w + x]:
                seen[y * w + x] = 1
                queue.append((x, y))
    while queue:
        x, y = queue.popleft()
        for nx, ny in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
            if nx < 0 or ny < 0 or nx >= w or ny >= h:
                continue
            i = ny * w + nx
            if seen[i] or not is_checker(rows[ny], nx, bpp):
                continue
            seen[i] = 1
            queue.append((nx, ny))
    return seen


def bbox(w, h, background):
    left, top, right, bottom = w, h, -1, -1
    for y in range(h):
        for x in range(w):
            if not background[y * w + x]:
                left = min(left, x)
                right = max(right, x)
                top = min(top, y)
                bottom = max(bottom, y)
    return left, top, right + 1, bottom + 1


def write_png(path, width, height, rgba):
    rows = []
    for y in range(height):
        rows.append(b"\x00" + bytes(rgba[y * width * 4:(y + 1) * width * 4]))

    def chunk(tag, body):
        return (struct.pack(">I", len(body)) + tag + body
                + struct.pack(">I", zlib.crc32(tag + body) & 0xFFFFFFFF))

    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(b"".join(rows), 9))
    png += chunk(b"IEND", b"")
    Path(path).write_bytes(png)


def main():
    source, out = sys.argv[1], sys.argv[2]
    size = int(sys.argv[3]) if len(sys.argv) > 3 else 256

    w, h, bpp, rows = load(source)
    background = cut_background(w, h, bpp, rows)
    left, top, right, bottom = bbox(w, h, background)
    wide, tall = right - left, bottom - top

    # A square canvas, a little wider than the mark, so the tile's corner
    # radius has room. The mark is never stretched: it is centred as it is.
    side = int(max(wide, tall) * 1.06)
    scale = size / side

    rgba = bytearray(size * size * 4)
    for y in range(size):
        for x in range(size):
            # Box average of the source under this output pixel.
            sx0 = (x + 0.5) / scale - side / 2 + (left + right) / 2
            sy0 = (y + 0.5) / scale - side / 2 + (top + bottom) / 2
            half = 0.5 / scale
            r = g = b = a = 0.0
            n = 0
            for yy in range(int(sy0 - half), int(sy0 + half) + 1):
                for xx in range(int(sx0 - half), int(sx0 + half) + 1):
                    n += 1
                    if xx < 0 or yy < 0 or xx >= w or yy >= h or background[yy * w + xx]:
                        continue
                    r += rows[yy][xx * bpp]
                    g += rows[yy][xx * bpp + 1]
                    b += rows[yy][xx * bpp + 2]
                    a += 255
            if n == 0 or a == 0:
                continue
            i = (y * size + x) * 4
            rgba[i] = round(r / (a / 255))
            rgba[i + 1] = round(g / (a / 255))
            rgba[i + 2] = round(b / (a / 255))
            rgba[i + 3] = round(a / n)

    write_png(out, size, size, rgba)
    print(f"wrote {out}: {size}x{size}, mark {wide}x{tall} from {left},{top}")


if __name__ == "__main__":
    main()
