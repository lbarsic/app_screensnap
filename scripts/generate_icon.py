"""Build assets/app.ico from a generated crop-mark glyph.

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


LIGHT = (2, 156, 255, 255)
DARK = (0, 98, 177, 255)


def _ring_mask(s: int) -> Image.Image:
    """Thick rounded-square ring — same proportions as the PDF Password Remover C."""
    mask = Image.new("L", (s, s), 0)
    d = ImageDraw.Draw(mask)
    r_out = int(round(s * 0.22))
    thick = s // 4
    r_in = max(4, int(round(s * 0.08)))
    d.rounded_rectangle([0, 0, s - 1, s - 1], radius=r_out, fill=255)
    d.rounded_rectangle(
        [thick, thick, s - 1 - thick, s - 1 - thick], radius=r_in, fill=0
    )
    return mask


def _layer(size: int, color: tuple[int, int, int, int], ss: int = 4) -> Image.Image:
    mask = _ring_mask(size * ss).resize((size, size), Image.Resampling.LANCZOS)
    layer = Image.new("RGBA", (size, size), color)
    layer.putalpha(mask)
    return layer


def draw_logo(size: int = 512) -> Image.Image:
    """Capture-window mark in the PDF Password Remover icon language.

    Same cyan face, dark right-hand extrusion, and rounded-square ring;
    the ring stays closed so it reads as a screenshot frame instead of a C.
    """
    dx = max(1, int(round(size * 0.07)))
    canvas = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    canvas.alpha_composite(_layer(size, DARK), (dx, 0))
    canvas.alpha_composite(_layer(size, LIGHT), (0, 0))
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
