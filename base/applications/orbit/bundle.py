#!/usr/bin/env python3
# PROJECT:     RVW OS file manager
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Add the RVW OS layer to the official Orbit program
# COPYRIGHT:   Copyright 2026 RVW OS

"""usage: bundle.py orbit.zip RvwFiles.dll outdir      Orbit.dll, made by build.sh, is beside RvwFiles.dll
       bundle.py --extract orbit.zip outdir        writes the managed libraries that Orbit carries

Orbit is one .NET program file that carries its libraries. This writes the same file again
with one more library and tells the runtime to load it first, and gives the program the icon
and the name that it has in the system. The library of Orbit is replaced by the one that also
asks the added one about the folders of the system."""

import io
import json
import os
import struct
import sys
import zipfile
import zlib

MARK = bytes.fromhex("8b1202b96a612038727b930214d7a03213f5b9e6efae3318ee3b2dce24b36aae")
UNKNOWN, ASSEMBLY, NATIVE, DEPS, CONFIG = range(5)
LAYER = "RvwFiles"
NAME = "Orbit Explorer"


def read_string(stream):
    size = shift = 0
    while True:
        byte = stream.read(1)[0]
        size |= (byte & 0x7F) << shift
        shift += 7
        if not byte & 0x80:
            return stream.read(size).decode("utf-8")


def write_string(text):
    data = text.encode("utf-8")
    size, head = len(data), bytearray()
    while size >= 0x80:
        head.append(size & 0x7F | 0x80)
        size >>= 7
    head.append(size)
    return bytes(head) + data


def unpack(program):
    """Return the host, the identifier, the flags and the (type, name, data) entries."""
    mark = program.find(MARK)
    if mark < 0 or program.find(MARK, mark + 1) >= 0:
        sys.exit("bundle.py: this is not a single-file .NET program")
    start, = struct.unpack_from("<q", program, mark - 8)
    stream = io.BytesIO(program)
    stream.seek(start)
    major, minor, count = struct.unpack("<IIi", stream.read(12))
    if major != 6:
        sys.exit("bundle.py: bundle version %d is not known" % major)
    ident = read_string(stream)
    flags = struct.unpack("<qqqqQ", stream.read(40))[4]
    entries, first = [], start
    for _ in range(count):
        offset, size, packed, kind = struct.unpack("<qqqB", stream.read(25))
        name = read_string(stream)
        data = program[offset:offset + (packed or size)]
        if packed:
            data = zlib.decompress(data, -15)
        if len(data) != size:
            sys.exit("bundle.py: %s is damaged" % name)
        entries.append((kind, name, data))
        first = min(first, offset)
    return bytearray(program[:first]), mark, ident, flags, entries


def extend(entries, layer, library):
    result = []
    for kind, name, data in entries:
        if name == "Orbit.dll":
            data = library
        elif kind == CONFIG:
            config = json.loads(data.decode("utf-8-sig"))
            properties = config["runtimeOptions"].setdefault("configProperties", {})
            properties["STARTUP_HOOKS"] = LAYER
            properties["System.Runtime.TieredPGO"] = False
            # The live system and the first start after the installation do not have the libraries of ICU
            properties["System.Globalization.UseNls"] = True
            data = json.dumps(config, indent=2).encode()
        elif kind == DEPS:
            deps = json.loads(data.decode("utf-8-sig"))
            for target in deps["targets"].values():
                for library in target.values():
                    if "Orbit.dll" in library.get("runtime", {}):
                        library["runtime"][LAYER + ".dll"] = {}
            data = json.dumps(deps, indent=2).encode()
        result.append((kind, name, data))
    result.append((ASSEMBLY, LAYER + ".dll", layer))
    return result


def resources(host):
    """Yield the (type, place of the data entry, position of the data, size) of each resource."""
    pe, = struct.unpack_from("<I", host, 0x3C)
    sections, optional = struct.unpack_from("<H12xH", host, pe + 6)
    table = pe + 24 + optional
    root, = struct.unpack_from("<I", host, pe + 24 + 112 + 2 * 8)
    for i in range(sections):
        size, address, length, start = struct.unpack_from("<IIII", host, table + 40 * i + 8)
        if address <= root < address + max(size, length):
            break
    else:
        sys.exit("bundle.py: Orbit has no resources")
    base = start + root - address

    def walk(place, kind):
        named, numbered = struct.unpack_from("<HH", host, place + 12)
        for n in range(named + numbered):
            ident, offset = struct.unpack_from("<II", host, place + 16 + 8 * n)
            if offset >> 31:
                yield from walk(base + (offset & 0x7FFFFFFF), ident if kind is None else kind)
            else:
                rva, length = struct.unpack_from("<II", host, base + offset)
                yield kind, base + offset, rva - address + start, length

    return start - address, list(walk(base, None))


def rename(block, names):
    """Write a version block again with other values for some of its strings."""
    length, size, text = struct.unpack_from("<HHH", block)
    end = 6
    while block[end:end + 2] != b"\0\0":
        end += 2
    key = block[6:end].decode("utf-16-le")
    head = (end + 2 + 3) & ~3
    body = block[head:length]
    value = body[:size * 2 if text else size]
    if key in names:
        value = (names[key] + "\0").encode("utf-16-le")
        size = len(value) // 2
    result = block[:head] + value
    at = (len(body[:len(value)]) + 3) & ~3 if key not in names else len(body)
    while at < len(body):
        child, = struct.unpack_from("<H", body, at)
        if child == 0:
            break
        result += b"\0" * (-len(result) % 4) + rename(body[at:at + child], names)
        at = (at + child + 3) & ~3
    return struct.pack("<HHH", len(result), size, text) + result[6:]


def dress(host, icon):
    """The icon and the name are written where the old pictures were."""
    delta, found = resources(host)
    old = [item for item in found if item[0] == 3]
    group = next(item for item in found if item[0] == 14)
    version = next(item for item in found if item[0] == 16)
    count, = struct.unpack_from("<H", icon, 4)
    if count != len(old) or struct.unpack_from("<H", host, group[2] + 4)[0] != count:
        sys.exit("bundle.py: orbit.ico needs %d pictures" % len(old))
    place, limit = min(item[2] for item in old), max(item[2] + item[3] for item in old)
    pieces = []
    for i in range(count):
        width, height, _, _, planes, bits, size, offset = struct.unpack_from("<BBBBHHII", icon, 6 + 16 * i)
        ident, = struct.unpack_from("<H", host, group[2] + 6 + 14 * i + 12)
        struct.pack_into("<BBBBHHIH", host, group[2] + 6 + 14 * i, width, height, 0, 0, planes, bits, size, ident)
        pieces.append((old[ident - 1][1], icon[offset:offset + size]))
    block = bytes(host[version[2]:version[2] + version[3]])
    pieces.append((version[1], rename(block, {"FileDescription": NAME, "ProductName": NAME})))
    host[place:limit] = bytes(limit - place)
    for entry, data in pieces:
        place = (place + 7) & ~7
        if place + len(data) > limit:
            sys.exit("bundle.py: orbit.ico is too large")
        host[place:place + len(data)] = data
        struct.pack_into("<II", host, entry, place - delta, len(data))
        place += len(data)
    return host


def pack(host, mark, ident, flags, entries, path):
    places, special = [], {DEPS: (0, 0), CONFIG: (0, 0)}
    with open(path, "wb") as out:
        out.write(host)
        for kind, name, data in entries:
            step = 4096 if kind == ASSEMBLY else 16
            out.write(b"\0" * (-out.tell() % step))
            places.append((out.tell(), len(data), kind, name))
            if kind in special:
                special[kind] = (out.tell(), len(data))
            out.write(data)
        start = out.tell()
        out.write(struct.pack("<IIi", 6, 0, len(entries)) + write_string(ident))
        out.write(struct.pack("<qqqqQ", *special[DEPS], *special[CONFIG], flags))
        for offset, size, kind, name in places:
            out.write(struct.pack("<qqqB", offset, size, 0, kind) + write_string(name))
        out.seek(mark - 8)
        out.write(struct.pack("<q", start))


def extract(source, outdir):
    with zipfile.ZipFile(source) as archive:
        name = next(n for n in archive.namelist() if n.lower().endswith("orbit.exe"))
        entries = unpack(archive.read(name))[4]
    for kind, name, data in entries:
        # A library without the header of the runtime cannot be a reference
        if kind == ASSEMBLY and b"BSJB" in data and "/" not in name and "\\" not in name:
            with open(os.path.join(outdir, name), "wb") as out:
                out.write(data)


def main():
    if sys.argv[1] == "--extract":
        return extract(*sys.argv[2:4])
    source, layer, outdir = sys.argv[1:4]
    os.makedirs(outdir, exist_ok=True)
    with zipfile.ZipFile(source) as archive:
        for info in archive.infolist():
            name = info.filename.replace("\\", "/")
            if info.is_dir() or ".." in name.split("/"):
                continue
            path = os.path.join(outdir, name)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            data = archive.read(info)
            if os.path.basename(name).lower() != "orbit.exe":
                with open(path, "wb") as out:
                    out.write(data)
                continue
            host, mark, ident, flags, entries = unpack(data)
            library = os.path.join(os.path.dirname(os.path.abspath(layer)), "Orbit.dll")
            with open(layer, "rb") as stream, open(library, "rb") as other:
                entries = extend(entries, stream.read(), other.read())
            with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "orbit.ico"), "rb") as stream:
                host = dress(host, stream.read())
            pack(host, mark, "RVW" + ident[3:], flags, entries, path)


if __name__ == "__main__":
    main()
