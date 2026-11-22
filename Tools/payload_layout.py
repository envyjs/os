#!/usr/bin/env python3
"""Compute the ISO and BIOS payload layout from the linked payload size."""
import pathlib
import sys


def main():
    if len(sys.argv) != 4:
        raise ValueError("Usage: payload_layout.py payload.bin readme.txt output.inc")
    payload = pathlib.Path(sys.argv[1]).stat().st_size
    readme = pathlib.Path(sys.argv[2]).stat().st_size
    sectors = (payload + 2047) // 2048 + 2
    if sectors >= 0xFFFF:
        raise ValueError("BIOS payload exceeds the 16-bit sector-count limit")
    readme_blocks = max(1, (readme + 2047) // 2048)
    content = "\n".join((
        "; Generated from the linked payload and README sizes.",
        "%%define STAGE2_SECTORS %d" % sectors,
        "%define README_LBA (STAGE2_LBA + STAGE2_SECTORS)",
        "%%define ISO_BLOCKS (README_LBA + %d)" % readme_blocks,
        "",
    ))
    output = pathlib.Path(sys.argv[3])
    output.parent.mkdir(parents=True, exist_ok=True)
    if not output.is_file() or output.read_text(encoding="ascii") != content:
        output.write_text(content, encoding="ascii")
    print("Boot image layout: %d stage-two blocks, %d ISO blocks." %
          (sectors, sectors + 25 + readme_blocks))


if __name__ == "__main__":
    try:
        main()
    except Exception as error:
        print("ERROR: " + str(error), file=sys.stderr)
        sys.exit(1)
