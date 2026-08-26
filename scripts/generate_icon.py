"""Build assets/app.ico from the C-frame plus a camera in the hole.

Windows Explorer ignores PNG-compressed icons under 256px inside a PE
file, which is why a 256-only .ico shows up as the generic icon.
Small sizes are stored as 32-bit BMP; 256px stays PNG.
"""
from __future__ import annotations

import struct
from io import BytesIO
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
ASSETS = ROOT / "assets"
SOURCE = ASSETS / "icon_source.png"
OUT = ASSETS / "app.ico"
SIZES = (16, 20, 24, 32, 40, 48, 64, 128, 256)


def _and_mask(width: int, height: int, pixels: list[tuple[int, int, int, int]]) -> bytes:
    """1-bpp AND mask, rows padded to 32 bits, bottom-up. 1 = transparent."""
    row_bytes = ((width + 31) // 32) * 4
    out = bytearray()
    for y in range(height - 1, -1, -1):
        row = bytearray(row_bytes)
        col = 0
        bitpos = 0
        for x in range(width):
            a = pixels[y * width + x][3]
            if a == 0:
                row[col] |= 0x80 >> bitpos
            bitpos += 1
            if bitpos == 8:
                bitpos = 0
                col += 1
        out.extend(row)
    return bytes(out)


def _pixels(im: Image.Image) -> list[tuple[int, int, int, int]]:
    im = im.convert("RGBA")
    raw = im.tobytes()
    out = []
    for i in range(0, len(raw), 4):
        out.append((raw[i], raw[i + 1], raw[i + 2], raw[i + 3]))
    return out


def _dib_icon(im: Image.Image) -> bytes:
    im = im.convert("RGBA")
    w, h = im.size
    pixels = _pixels(im)
    xor = bytearray()
    for y in range(h - 1, -1, -1):
        for x in range(w):
            r, g, b, a = pixels[y * w + x]
            xor.extend((b, g, r, a))
    mask = _and_mask(w, h, pixels)
    header = struct.pack(
        "<IiiHHIIiiII",
        40, w, h * 2, 1, 32, 0, len(xor) + len(mask), 0, 0, 0, 0,
    )
    return header + xor + mask


def _png_icon(im: Image.Image) -> bytes:
    buf = BytesIO()
    im.convert("RGBA").save(buf, format="PNG")
    return buf.getvalue()


def write_ico(images: list[Image.Image], dest: Path) -> None:
    blobs: list[bytes] = []
    for im in images:
        if im.size[0] >= 256:
            blobs.append(_png_icon(im))
        else:
            blobs.append(_dib_icon(im))

    count = len(images)
    offset = 6 + 16 * count
    entries = bytearray()
    for im, blob in zip(images, blobs):
        w, h = im.size
        entries += struct.pack(
            "<BBBBHHII",
            w if w < 256 else 0,
            h if h < 256 else 0,
            0, 0, 1, 32, len(blob), offset,
        )
        offset += len(blob)

    dest.write_bytes(b"".join((struct.pack("<HHH", 0, 1, count), entries, *blobs)))


FRAME = ASSETS / "c_frame.png"

CYAN = (2, 156, 255, 255)
NAVY = (15, 23, 42, 255)
GLASS = (186, 224, 255, 255)
RED = (239, 68, 68, 255)


def _r(size: int, v: float) -> int:
    return int(round(v * size / 512.0))


def _hole_mask(frame: Image.Image) -> Image.Image:
    """Opaque mask of the C's inner hole (flood-fill from the center)."""
    px = frame.load()
    w, h = frame.size
    mask = Image.new("L", (w, h), 0)
    mp = mask.load()
    stack = [(w // 2, h // 2)]
    seen = set()
    while stack:
        x, y = stack.pop()
        if (x, y) in seen or x < 0 or y < 0 or x >= w or y >= h:
            continue
        seen.add((x, y))
        if px[x, y][3] > 32:
            continue
        mp[x, y] = 255
        stack.extend(((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)))
    return mask


def _draw_camera(im: Image.Image) -> None:
    """Simple camera sitting in the C's hole (centered on a 512 canvas)."""
    d = ImageDraw.Draw(im)
    s = im.size[0]

    def p(v):
        return _r(s, v)

    d.rounded_rectangle([p(168), p(214), p(344), p(348)], radius=p(28), fill=CYAN)
    d.rounded_rectangle([p(286), p(188), p(334), p(224)], radius=p(12), fill=CYAN)
    d.ellipse([p(214), p(232), p(298), p(316)], fill=NAVY)
    d.ellipse([p(230), p(248), p(282), p(300)], fill=GLASS)
    d.ellipse([p(244), p(262), p(268), p(286)], fill=CYAN)
    d.ellipse([p(184), p(232), p(208), p(256)], fill=RED)


def draw_logo(size: int = 512) -> Image.Image:
    """PDF-style C with a camera in the hole."""
    frame = Image.open(FRAME).convert("RGBA").resize((size, size), Image.Resampling.LANCZOS)
    hole = _hole_mask(frame)
    plate = Image.new("RGBA", (size, size), NAVY)
    plate.putalpha(hole)
    cam = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    _draw_camera(cam)
    canvas = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    canvas.alpha_composite(plate)
    canvas.alpha_composite(cam)
    canvas.alpha_composite(frame)
    return canvas


def main() -> None:
    ASSETS.mkdir(parents=True, exist_ok=True)
    src = draw_logo(512)
    src.save(SOURCE)
    images = [src.resize((s, s), Image.Resampling.LANCZOS) for s in SIZES]
    write_ico(images, OUT)
    print("wrote", OUT, OUT.stat().st_size, "bytes", "sizes", list(SIZES))


if __name__ == "__main__":
    main()
