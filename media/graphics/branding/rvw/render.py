#!/usr/bin/env python3
# PROJECT:     RVW OS artwork
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Render the RVW OS mark into the boot, setup, About and Start button images, and the default wallpaper
# COPYRIGHT:   Copyright 2026 RVW OS

# Needs cairosvg, numpy and Pillow. Normal builds use the checked-in images.

import io
import os
import struct

import cairosvg
import numpy
from PIL import Image, ImageDraw, ImageEnhance, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", "..", ".."))


def path(*parts):
    return os.path.join(ROOT, *parts)


def mark(size, name="rvw-mark.svg"):
    data = cairosvg.svg2png(url=os.path.join(HERE, name), output_width=size, output_height=size)
    return Image.open(io.BytesIO(data)).convert("RGBA")


def logo(width):
    data = cairosvg.svg2png(url=os.path.join(HERE, "rvw-logo.svg"), output_width=width)
    return Image.open(io.BytesIO(data)).convert("RGBA")


def text(size, color, words):
    font = ImageFont.truetype(path("media", "fonts", "selawksb.ttf"), size)
    left, top, right, bottom = font.getbbox(words)
    image = Image.new("RGBA", (right - left + 4, bottom - top + 4))
    ImageDraw.Draw(image).text((2 - left, 2 - top), words, font=font, fill=color)
    return image


def lockup(width, color):
    name = logo(width)
    suffix = text(round(name.height * 0.98), color, "OS")
    gap = name.height // 5
    image = Image.new("RGBA", (name.width + gap + suffix.width, name.height + 4))
    image.alpha_composite(name)
    image.alpha_composite(suffix, (name.width + gap, max(0, round(name.height * 0.96) - suffix.height)))
    return image


def about_banner():
    width, height, edge, center = 413, 72, numpy.array((16, 20, 30)), numpy.array((28, 40, 62))
    y, x = numpy.mgrid[0:height, 0:width]
    glow = numpy.clip(1 - numpy.hypot((x - width / 2) / 200, (y - 28) / 34), 0, 1)[..., None]
    image = Image.fromarray((edge + (center - edge) * glow).round().astype("uint8")).convert("RGBA")
    name = lockup(110, "#ffffff")
    image.alpha_composite(name, ((width - name.width) // 2, 12))
    image.convert("RGB").save(path("dll", "win32", "shell32", "res", "bitmaps", "aboutbanner.bmp"))
    image.convert("RGB").save(path("dll", "win32", "syssetup", "resources", "reactos.bmp"))


def alpha_logo():
    # A grey-blue OS reads on the light and on the dark theme
    name = lockup(178, "#7f92b0")
    layer = Image.new("RGBA", (320, 159))
    layer.alpha_composite(name, ((320 - name.width) // 2, 50))
    for folder in (("dll", "cpl", "sysdm", "resources"), ("base", "system", "userinit", "res")):
        layer.convert("RGB").save(path(*folder, "rosbitmap.bmp"))
        layer.getchannel("A").save(path(*folder, "rosbitmap_mask.bmp"))


def logon():
    target = path("base", "system", "logonui", "res", "123.bmp")
    image = Image.new("RGBA", (137, 86), (111, 149, 228, 255))
    name = lockup(74, "#ffffff")
    image.alpha_composite(name, ((137 - name.width) // 2, (86 - name.height) // 2))
    image.convert("RGB").save(target)


def setup():
    image = Image.new("RGBA", (164, 400), "black")
    name = lockup(86, "#ffffff")
    image.alpha_composite(name, ((164 - name.width) // 2, 176))
    image.convert("RGB").save(path("base", "setup", "libernt", "res", "watermark.bmp"))


def boot():
    icon = Image.new("RGBA", (48, 42))
    name = logo(48)
    icon.alpha_composite(name, (0, (42 - name.height) // 2))
    pixels = numpy.asarray(icon).astype("uint16")
    pixels[..., :3] = (pixels[..., :3] * pixels[..., 3:] + 127) // 255
    with open(path("bootloader", "gui", "assets", "logo.rgba"), "wb") as target:
        target.write(pixels.astype("uint8").tobytes())


def start_button():
    for name, light in (("default", 1.0), ("hover", 1.15), ("pressed", 0.85)):
        image = Image.new("RGBA", (640, 640))
        icon = mark(600)
        alpha = icon.getchannel("A")
        icon = ImageEnhance.Brightness(icon).enhance(light)
        icon.putalpha(alpha)
        image.alpha_composite(icon, (20, 20))
        image.save(path("media", "graphics", "start-button", name + ".png"))


def icons():
    folders = {
        path("base", "shell", "explorer", "res", "ico", "258.ico"): (16, 20, 24, 28, 32, 36, 40, 48, 64),
        path("image", "data", "icon.ico"): (16, 20, 24, 28, 32, 36, 40, 48, 64),
        path("subsystems", "win", "win32k", "user", "user32", "resources", "oic_reactos.ico"): (16, 32, 48),
        path("base", "applications", "osk", "res", "reactos.ico"): (16,),
    }
    for target, sizes in folders.items():
        frames = [mark(size) for size in sizes]
        frames[-1].save(target, sizes=[(size, size) for size in sizes], append_images=frames[:-1],
                        bitmap_format="bmp")
    frames = [mark(size, "rvw-antivirus.svg") for size in (16, 20, 24, 32, 40, 48, 64, 128, 256)]
    frames[-1].save(path("base", "applications", "rvwguard", "rvwguard.ico"), sizes=[frame.size for frame in frames],
                    append_images=frames[:-1])
    image = Image.new("RGBA", (25, 20), "black")
    image.alpha_composite(mark(18), (3, 1))
    image.convert("RGB").save(path("base", "shell", "explorer", "res", "bmp", "143.bmp"))


def rle4(image):
    """Write a 16 colour RLE4 bitmap, the format the VGA boot screen takes"""
    width, height = image.size
    colors = (image.getpalette() + [0] * 48)[:48]
    pixels, data = image.load(), bytearray()
    for y in range(height - 1, -1, -1):
        x = 0
        while x < width:
            run = 1
            while x + run < width and run < 255 and pixels[x + run, y] == pixels[x, y]:
                run += 1
            data += bytes((run, pixels[x, y] * 17))
            x += run
        data += b"\0\0"
    data[-1] = 1
    palette = b"".join(bytes((colors[i + 2], colors[i + 1], colors[i], 0)) for i in range(0, 48, 3))
    header = struct.pack("<IiiHHIIiiII", 40, width, height, 1, 4, 2, len(data), 2835, 2835, 16, 16)
    return b"BM" + struct.pack("<IHHI", 118 + len(data), 0, 0, 118) + header + palette + bytes(data)


def loading_screen():
    folder = path("ntos", "inbv", "resources")
    name = logo(300)
    image = Image.new("RGBA", name.size, "black")
    image.alpha_composite(name)
    image.convert("RGB").save(os.path.join(folder, "gop_mark.bmp"))

    image = Image.new("RGBA", (652, 120))
    name = lockup(260, "#ffffff")
    image.alpha_composite(name, ((652 - name.width) // 2, (120 - name.height) // 2))
    rows = numpy.asarray(image)[::-1][..., [2, 1, 0, 3]].tobytes()
    header = struct.pack("<IiiHHIIiiII", 124, 652, 120, 1, 32, 3, len(rows), 0, 0, 0, 0)
    header += struct.pack("<IIII4s", 0xFF0000, 0xFF00, 0xFF, 0xFF000000, b"BGRs") + bytes(48) + struct.pack("<4I", 4, 0, 0, 0)
    with open(os.path.join(folder, "reactos_logo.bmp"), "wb") as target:
        target.write(b"BM" + struct.pack("<IHHI", 138 + len(rows), 0, 0, 138) + header + rows)

    image = Image.new("RGBA", (190, 224), "black")
    name = lockup(118, "#ffffff")
    image.alpha_composite(name, ((190 - name.width) // 2, (224 - name.height) // 2))
    image = image.convert("RGB").quantize(16, dither=Image.Dither.NONE)
    colors = image.getpalette()[:48]
    black = min(range(len(colors) // 3), key=lambda i: sum(colors[i * 3:i * 3 + 3]))
    order = [black] + [i for i in range(len(colors) // 3) if i != black]
    with open(os.path.join(folder, "logo.bmp"), "wb") as target:
        target.write(rle4(image.remap_palette(order)))

    image = Image.new("RGB", (260, 26))
    font = ImageFont.truetype(path("media", "fonts", "FreeSans.ttf"), 11)
    ImageDraw.Draw(image).text((1, 0), "\u00a9 2026 RVW OS, based on LiberNT and ReactOS", font=font, fill="white")
    ImageDraw.Draw(image).text((1, 13), "\u00a9 1996\u20132026 ReactOS Team & Contributors", font=font, fill="white")
    gray = image.convert("L").point(lambda value: value // 17)
    gray.putpalette([level for step in range(16) for level in (step * 17,) * 3])
    with open(os.path.join(folder, "copyright.bmp"), "wb") as target:
        target.write(rle4(gray))


def wallpaper(name, sky, floor, waves, strength):
    width, height = 1920, 1080
    y, x = numpy.mgrid[0:height, 0:width].astype("float32")
    x, y = x / width, y / height
    sky, floor = (numpy.array(color, "float32") for color in (sky, floor))
    image = sky + (floor - sky) * y[..., None]
    for color, base, swing, turns, phase in waves:
        line = base + swing * numpy.sin(turns * 2 * numpy.pi * x + phase) - 0.12 * x
        depth = y - line
        body = numpy.where(depth > 0, numpy.exp(-depth * 5.0), numpy.exp(numpy.minimum(depth, 0) * 160.0))
        color = numpy.array(color, "float32")
        if sum(sky) > 380:
            image += (color - image) * (strength * body)[..., None]
        else:
            image += (strength * body)[..., None] * color
    image += numpy.random.default_rng(1).random((height, width, 1)).astype("float32")
    Image.fromarray(numpy.clip(image, 0, 255).astype("uint8")).save(path("modules", "wallpapers", name))


def wallpapers():
    sea = (((40, 108, 246), 0.60, 0.13, 1.1, 0.2), ((20, 168, 208), 0.70, 0.10, 1.4, 1.7),
           ((38, 204, 140), 0.80, 0.08, 1.2, 3.0))
    dusk = (((92, 70, 230), 0.52, 0.10, 0.9, 1.0), ((30, 120, 240), 0.66, 0.12, 1.2, 2.6),
            ((24, 190, 200), 0.82, 0.07, 1.6, 0.4))
    forest = (((14, 120, 150), 0.50, 0.09, 1.3, 2.2), ((24, 170, 120), 0.66, 0.12, 0.9, 0.6),
              ((130, 226, 140), 0.84, 0.06, 1.5, 1.9))
    wallpaper("RVW Dark.png", (13, 14, 20), (18, 20, 32), sea, 0.26)
    wallpaper("RVW Dusk.png", (12, 10, 26), (16, 20, 44), dusk, 0.30)
    wallpaper("RVW Forest.png", (8, 16, 18), (10, 28, 28), forest, 0.26)
    wallpaper("RVW Light.png", (238, 244, 250), (222, 234, 244), sea, 0.42)


if __name__ == "__main__":
    for step in (about_banner, alpha_logo, logon, setup, boot, start_button, icons, loading_screen,
                 wallpapers):
        step()
