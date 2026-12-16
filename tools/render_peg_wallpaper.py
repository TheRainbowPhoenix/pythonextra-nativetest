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
    # Deduplicate native 4x2 pixel blocks losslessly. Each 16-byte tile can
    # be drawn directly, and the 16-bit index gives O(1) clipped access.
    tiles = []
    lookup = {}
    indices = bytearray()
    for y in range(0, H, 2):
        for x in range(0, W, 4):
            offset = (y * W + x) * 2
            tile = bytes(rgb565[offset:offset + 8] +
                         rgb565[offset + W * 2:offset + W * 2 + 8])
            if tile not in lookup:
                lookup[tile] = len(tiles)
                tiles.append(tile)
            indices.extend(lookup[tile].to_bytes(2, "big"))
    packed = bytes(indices) + b"".join(tiles)
    assert len(packed) < len(rgb565) // 3
    # Independent lossless round trip before embedding anything.
    restored = bytearray(len(rgb565))
    for y in range(0, H, 2):
        for x in range(0, W, 4):
            i = ((y // 2) * (W // 4) + x // 4) * 2
            tile = tiles[int.from_bytes(indices[i:i + 2], "big")]
            offset = (y * W + x) * 2
            restored[offset:offset + 8] = tile[:8]
            restored[offset + W * 2:offset + W * 2 + 8] = tile[8:]
    assert restored == rgb565
    (OUT / "wallpaper.tiles").write_bytes(packed)
    print(f"Wallpaper: {len(packed)} bytes, {len(tiles)} native tiles, "
          f"{100 * (1 - len(packed) / len(rgb565)):.1f}% smaller, lossless")


if __name__ == "__main__":
    main()
