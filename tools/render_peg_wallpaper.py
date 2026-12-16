#!/usr/bin/env python3
"""Offline rasterization and ordered dithering for the PEG RGB565 wallpaper."""
from pathlib import Path
import io
import cairosvg
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "uitron/peg_vendor/assets/tron-wallpaper.svg"
OUT = ROOT / "build/pegcpp"
W, H = 320, 528
BAYER = (
    (0, 8, 2, 10),
    (12, 4, 14, 6),
    (3, 11, 1, 9),
    (15, 7, 13, 5),
)


def quantize(value, levels, threshold):
    # Ordered rounding to the chosen retro palette, with a centered threshold.
    level = min(levels, (value * levels * 16 + threshold * 255 + 127) // (255 * 16))
    return (level * 255 + levels // 2) // levels


def expand(value):
    r, g, b = value >> 11, (value >> 5) & 63, value & 31
    return (r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2)


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    raster = cairosvg.svg2png(url=str(SOURCE), output_width=W, output_height=H)
    image = Image.open(io.BytesIO(raster)).convert("RGB")
    pixels = image.load()
    rgb565 = bytearray()
    preview = bytearray()
    for y in range(H):
        for x in range(W):
            threshold = BAYER[y & 3][x & 3]
            r, g, b = pixels[x, y]
            # Dither into 4/5/4-bit channels, then store native RGB565.
            r = quantize(r, 15, threshold)
            g = quantize(g, 31, threshold)
            b = quantize(b, 15, threshold)
            word = (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)
            rgb565.extend((word >> 8, word & 255))
            preview.extend(expand(word))
    assert len(rgb565) == W * H * 2
    (OUT / "wallpaper.rgb565").write_bytes(rgb565)
    Image.frombytes("RGB", (W, H), bytes(preview)).save(OUT / "wallpaper.png")
    print(f"Wallpaper: {W}x{H}, {len(rgb565)} bytes, big-endian RGB565")


if __name__ == "__main__":
    main()
