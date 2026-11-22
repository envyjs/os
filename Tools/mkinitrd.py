#!/usr/bin/env python3
"""Build a deterministic newc initramfs from the bootable source tree."""
import pathlib
import stat
import sys


EXCLUDED_TOP = {"kernel", "tools", "build", "platforms", "makefile"}


def align4(value):
    return (value + 3) & ~3


def emit(out, name, data, mode):
    encoded = name.encode("utf-8") + b"\0"
    if len(encoded) > 0xFFFFFFFF or len(data) > 0xFFFFFFFF:
        raise ValueError("initramfs entry too large: " + name)
    fields = (1, mode, 0, 0, 1, 0, len(data), 0, 0, 0, 0, len(encoded), 0)
    out.extend(b"070701")
    for field in fields:
        out.extend(("%08x" % field).encode("ascii"))
    out.extend(encoded)
    out.extend(b"\0" * (align4(len(out)) - len(out)))
    out.extend(data)
    out.extend(b"\0" * (align4(len(out)) - len(out)))


def main():
    if len(sys.argv) != 3:
        raise ValueError("Usage: mkinitrd.py source-root output.cpio")
    root = pathlib.Path(sys.argv[1]).resolve()
    output = pathlib.Path(sys.argv[2]).resolve()
    entries = []
    for path in sorted(root.iterdir(), key=lambda p: p.name.casefold()):
        if path.name.startswith(".") or path.name.casefold() in EXCLUDED_TOP:
            continue
        if not path.is_dir() and path.name.casefold().startswith(("readme", "security")):
            continue
        entries.append(path)
    out = bytearray()
    files = 0
    directories = 0
    for top in entries:
        paths = [top]
        if top.is_dir():
            paths.extend(sorted(top.rglob("*"), key=lambda p: p.as_posix().casefold()))
        for path in paths:
            if path.is_symlink():
                raise ValueError("symlink is not supported in initramfs: " + str(path))
            name = "Envy/" + path.relative_to(root).as_posix()
            if path.is_dir():
                emit(out, name, b"", stat.S_IFDIR | 0o755)
                directories += 1
            elif path.is_file():
                mode = stat.S_IFREG | (0o755 if path.stat().st_mode & 0o111 else 0o644)
                emit(out, name, path.read_bytes(), mode)
                files += 1
    emit(out, "TRAILER!!!", b"", 0)
    output.parent.mkdir(parents=True, exist_ok=True)
    if not output.is_file() or output.read_bytes() != out:
        output.write_bytes(out)
    print("Initramfs: %d files, %d directories, %d bytes." % (files, directories, len(out)))


if __name__ == "__main__":
    try:
        main()
    except Exception as error:
        print("ERROR: " + str(error), file=sys.stderr)
        sys.exit(1)
