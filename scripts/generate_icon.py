"""Build assets/app.ico from a generated camera glyph.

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


def draw_camera(size: int = 512) -> Image.Image:
    """Geometric camera matching the PDF Password Remover icon language."""
    im = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    s = size

    def r(v):
        return int(round(v * s / 512))

    d.rounded_rectangle(
        [r(16), r(16), r(496), r(496)],
        radius=r(112),
        fill=(37, 99, 235, 255),
    )

    # Camera body
    d.rounded_rectangle([r(96), r(196), r(416), r(400)], radius=r(48), fill=(15, 23, 42, 255))
    # Viewfinder bump
    d.rounded_rectangle([r(300), r(156), r(372), r(210)], radius=r(18), fill=(15, 23, 42, 255))
    # Lens ring
    d.ellipse([r(186), r(228), r(326), r(368)], fill=(37, 99, 235, 255))
    d.ellipse([r(214), r(256), r(298), r(340)], fill=(15, 23, 42, 255))
    d.ellipse([r(236), r(278), r(276), r(318)], fill=(147, 197, 253, 255))
    # Shutter dot
    d.ellipse([r(132), r(228), r(164), r(260)], fill=(239, 68, 68, 255))
    return im


def main() -> None:
    ASSETS.mkdir(parents=True, exist_ok=True)
    src = draw_camera(512)
    src.save(SOURCE)
    images = [src.resize((s, s), Image.Resampling.LANCZOS) for s in SIZES]
    write_ico(images, OUT)
    print("wrote", OUT, OUT.stat().st_size, "bytes", "sizes", list(SIZES))


if __name__ == "__main__":
    main()
