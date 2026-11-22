#!/usr/bin/env python3
"""Rasterize the panic screen's ASCII glyphs from the bundled Readex font."""
import struct
import sys
from pathlib import Path

from PIL import ImageFont


def main():
    source = Path(sys.argv[1])
    output = Path(sys.argv[2])
    size = 28
    font = ImageFont.truetype(str(source), size)
    ascent, _ = font.getmetrics()
    records = []
    pixels = bytearray()
    for codepoint in range(32, 127):
        char = chr(codepoint)
        mask, (left, top) = font.getmask2(char, mode="L", anchor="ls")
        width, height = mask.size
        advance = round(font.getlength(char))
        if not all(-128 <= value <= 127 for value in (left, top)):
            raise ValueError(f"glyph offset out of range for {char!r}")
        offset = 8 + 95 * 9 + len(pixels)
        records.append(struct.pack("<BbbBBI", advance, left, top, width, height, offset))
        coverage = bytes(mask)
        for start in range(0, len(coverage), 2):
            packed = 0
            for index, alpha in enumerate(coverage[start:start + 2]):
                packed |= (min(15, (alpha + 8) // 17) & 15) << (4 - index * 4)
            pixels.append(packed)
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(struct.pack("<4shH", b"RPF1", ascent, size) + b"".join(records) + pixels)


if __name__ == "__main__":
    main()
