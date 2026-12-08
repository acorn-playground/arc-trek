"""Pack TS-Trek's web-app icon into the two native RISC OS desktop formats."""
import struct

from PIL import Image


def _sprite(source, name, width, height, mode):
    # Fit in physical desktop units. Mode 12 pixels are twice as tall as wide.
    pixel_height = 2 if mode == 12 else 1
    scale = min(width / source.width, height * pixel_height / source.height)
    size = (round(source.width * scale), round(source.height * scale / pixel_height))
    icon = source.resize(size, Image.Resampling.LANCZOS)
    left, top = (width - icon.width) // 2, (height - icon.height) // 2
    words = (width + 7) // 8
    pixels = bytearray(4 * words * height)
    mask = bytearray(len(pixels))
    alpha = icon.getchannel("A")
    ink = icon.convert("L")
    for y in range(icon.height):
        for x in range(icon.width):
            if alpha.getpixel((x, y)) < 112:
                continue
            # Increase panel-line contrast at small sizes. Keep a dark keyline
            # where a thin stroke covered only part of a destination pixel.
            grey = max(0, min(255, (ink.getpixel((x, y)) - 160) * 2 + 160))
            colour = min(7, (255 - grey + 17) // 34)
            if x == 0 or x == icon.width - 1 or y == 0 or y == icon.height - 1 or any(
                alpha.getpixel(p) < 112 for p in ((x-1, y), (x+1, y), (x, y-1), (x, y+1))
            ):
                colour = max(6, colour)
            offset = (top + y) * words * 4 + (left + x) // 2
            shift = ((left + x) & 1) * 4
            pixels[offset] |= colour << shift
            mask[offset] |= 15 << shift

    length = 44 + len(pixels) + len(mask)
    return struct.pack("<I12s7I", length, name, words - 1, height - 1, 0,
                       (width * 4 - 1) % 32, 44, 44 + len(pixels), mode) + pixels + mask


def make_icons(reference, output):
    with Image.open(reference / "public/android-chrome-512x512.png") as image:
        source = image.convert("RGBA")
    source = source.crop(source.getchannel("A").point(lambda a: 255 if a >= 128 else 0).getbbox())
    for filename, mode, large, small in [("!Sprites", 12, 17, 9), ("!Sprites22", 20, 34, 17)]:
        sprites = (_sprite(source, b"!arctrek", 34, large, mode) +
                   _sprite(source, b"sm!arctrek", 17, small, mode))
        (output / filename).write_bytes(struct.pack("<3I", 2, 16, 16 + len(sprites)) + sprites)
