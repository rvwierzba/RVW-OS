#!/usr/bin/env python3
# PROJECT:     RVW OS file manager
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Add the RVW OS layer to the official Orbit program
# COPYRIGHT:   Copyright 2026 RVW OS

"""usage: bundle.py orbit.zip RvwFiles.dll outdir
       bundle.py --extract orbit.zip outdir        writes the managed libraries that Orbit carries

Orbit is one .NET program file that carries its libraries. This writes the same file again
with one more library and tells the runtime to load it first; nothing of Orbit is changed."""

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


def extend(entries, layer):
    result = []
    for kind, name, data in entries:
        if kind == CONFIG:
            config = json.loads(data.decode("utf-8-sig"))
            properties = config["runtimeOptions"].setdefault("configProperties", {})
            properties["STARTUP_HOOKS"] = LAYER
            properties["System.Runtime.TieredPGO"] = False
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
            with open(layer, "rb") as stream:
                entries = extend(entries, stream.read())
            pack(host, mark, "RVW" + ident[3:], flags, entries, path)


if __name__ == "__main__":
    main()
