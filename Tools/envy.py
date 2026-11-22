#!/usr/bin/env python3
"""Generate NASM ISO metadata for the Envy source tree."""
import pathlib
import re
import sys


def fail(message):
    raise ValueError(message)


def quote(value):
    if "'" in value or any(ord(char) < 0x20 or ord(char) > 0x7E for char in value):
        fail("Unsupported image filename: " + value)
    return "'" + value.replace("\\", "/") + "'"


def iso_name(value, directory):
    name = value.upper() + ("" if directory else ";1")
    if len(name) > 207:
        fail("ISO identifier too long: " + value)
    quote(name)
    return name


def entries(folder, top):
    excluded = {"kernel", "tools", "build", "platforms", "makefile"}
    children = []
    previous = ""
    for path in sorted(folder.iterdir(), key=lambda item: item.name.upper()):
        name = path.name
        if top and (name.startswith(".") or name.lower() in excluded):
            continue
        if not path.is_dir() and re.match(r"^(readme|security)(\..*)?$", name, re.I):
            continue
        if path.is_symlink():
            fail("Reparse points are not packaged: " + str(path))
        is_dir = path.is_dir()
        identifier = iso_name(name, is_dir)
        if identifier == previous:
            fail("ISO name collision: " + name)
        previous = identifier
        children.append({"path": path, "iso": identifier, "dir": is_dir})
    return children


def record_size(name):
    return 33 + len(name) + (1 if len(name) % 2 == 0 else 0)


def main():
    if len(sys.argv) not in (3, 4):
        fail("Usage: envy.py root output.inc [image-previews]")
    root = pathlib.Path(sys.argv[1]).resolve()
    output = pathlib.Path(sys.argv[2]).resolve()
    previews = pathlib.Path(sys.argv[3]).resolve() if len(sys.argv) == 4 else None
    dirs, files, stamps = [], [], []
    envy = {"path": root, "iso": "ENVY", "parent": 1, "number": 3}
    envy["children"] = entries(root, True)
    dirs.append(envy)
    for directory in dirs:
        for item in directory["children"]:
            if item["dir"]:
                item["node"] = {"path": item["path"], "iso": item["iso"],
                                 "parent": directory["number"], "number": len(dirs) + 3}
                item["node"]["children"] = entries(item["path"], False)
                dirs.append(item["node"])
            else:
                source = item["path"]
                packaged = source
                if previews:
                    preview = previews / source.relative_to(root)
                    if preview.is_file():
                        packaged = preview
                stat = packaged.stat()
                node = {"path": packaged, "iso": item["iso"], "size": stat.st_size}
                if node["size"] > 0xFFFFFFFF:
                    fail("File larger than single-extent ISO limit")
                item["node"] = node
                files.append(node)
                source_stat = source.stat()
                stamps.append("; // {} {} {}".format(source, source_stat.st_size,
                             int(source_stat.st_mtime * 1000)))
                if packaged != source:
                    stamps.append("; // {} {} {}".format(packaged, stat.st_size,
                                 int(stat.st_mtime * 1000)))

    next_block = 512
    for directory in dirs:
        used = 68
        for child in directory["children"]:
            size = record_size(child["iso"])
            if used % 2048 + size > 2048:
                used += 2048 - used % 2048
            used += size
        directory["size"] = ((used + 2047) // 2048) * 2048
        directory["lba"] = next_block
        next_block += directory["size"] // 2048
    for node in files:
        node["lba"] = next_block
        next_block += max(1, (node["size"] + 2047) // 2048)
    table_bytes = 22 + sum(8 + len(directory["iso"]) + len(directory["iso"]) % 2 for directory in dirs)
    little = next_block
    next_block += (table_bytes + 2047) // 2048
    big = next_block
    next_block += (table_bytes + 2047) // 2048

    lines = ['; Generated file. Source file timestamps make edits rebuild the ISO.']
    lines.extend(stamps)
    lines.extend(['%undef ISO_BLOCKS', '%define ISO_BLOCKS ' + str(next_block),
                  '%define ENVY_LBA ' + str(envy['lba']), '%define ENVY_SIZE ' + str(envy['size']),
                  '%define PATH_BYTES ' + str(table_bytes), '%define L_TABLE ' + str(little),
                  '%define M_TABLE ' + str(big), '%macro envy_body 0'])

    def rec(node, flags, identifier):
        lines.append('directory_record {}, {}, {}, {}'.format(node['lba'], node['size'], flags, identifier))

    for index, directory in enumerate(dirs):
        used = 68
        lines.append('block ' + str(directory['lba']))
        rec(directory, 2, '0')
        rec({'lba': 22, 'size': 2048} if index == 0 else dirs[directory['parent'] - 3], 2, '1')
        for item in directory['children']:
            size = record_size(item['iso'])
            if used % 2048 + size > 2048:
                used += 2048 - used % 2048
                lines.append('block ' + str(directory['lba'] + used // 2048))
            rec(item['node'], 2 if item['dir'] else 0, quote(item['iso']))
            used += size
    for node in files:
        lines.extend(['block ' + str(node['lba']), 'incbin ' + quote(str(node['path']))])

    def table(lba, big_endian):
        lines.extend(['block ' + str(lba), 'db 1, 0', 'be32 22' if big_endian else 'dd 22',
                      'be16 1' if big_endian else 'dw 1', 'db 0, 0', 'db 4, 0',
                      'be32 23' if big_endian else 'dd 23', 'be16 1' if big_endian else 'dw 1', "db 'DOCS'"])
        for directory in dirs:
            lines.extend(['db {}, 0'.format(len(directory['iso'])),
                          ('be32 ' if big_endian else 'dd ') + str(directory['lba']),
                          ('be16 ' if big_endian else 'dw ') + str(directory['parent']),
                          'db ' + quote(directory['iso'])])
            if len(directory['iso']) % 2:
                lines.append('db 0')

    table(little, False)
    table(big, True)
    lines.extend(['block ' + str(next_block), '%endmacro'])
    content = '\r\n'.join(lines) + '\r\n'
    old = output.read_text(encoding='utf-8') if output.is_file() else ''
    if old != content:
        with output.open('w', encoding='utf-8', newline='') as stream:
            stream.write(content)
    print('Envy image: {} files, {} directories, {} ISO blocks.'.format(len(files), len(dirs), next_block))


if __name__ == '__main__':
    try:
        main()
    except Exception as error:
        print('ERROR: ' + str(error), file=sys.stderr)
        sys.exit(1)
