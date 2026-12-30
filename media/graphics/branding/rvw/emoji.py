#!/usr/bin/env python3
# PROJECT:     RVW OS branding
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Draw the sheet and the table of the emoji window (Win+.) from Noto Color Emoji (OFL-1.1)
# COPYRIGHT:   Copyright 2026 RVW OS

import pathlib
import sys

from PIL import Image, ImageDraw, ImageFont

ROOT = pathlib.Path(__file__).resolve().parents[4]
OUT = ROOT / "base/shell/explorer/res"
FONT = sys.argv[1] if len(sys.argv) > 1 else "/usr/share/fonts/truetype/noto/NotoColorEmoji.ttf"
CELL = 40
PER_GROUP = 48

GROUPS = [
    "😀 😃 😄 😁 😆 😅 🤣 😂 🙂 😉 😊 😇 🥰 😍 🤩 😘 😋 😜 🤪 🤗 🤭 🤔 🤐 😏 😒 🙄 😬 😌 😔 😴 😷 🤒 🥵 🥶 🥴 🤯 🥳 😎 🤓 😕 😮 😳 🥺 😢 😭 😱 😡 😈",
    "👍 👎 👌 ✌️ 🤞 🤟 🤘 🤙 👈 👉 👆 👇 ☝️ ✋ 👋 🤝 👏 🙌 🙏 💪 ✍️ 🤏 👊 ✊ 👀 🧠 👶 👦 👧 👨 👩 👴 👵 👮 👷 🎅 🤷 🤦 💃 🕺 🚶 🏃 👪 💋 👑 🎩 👓 💍",
    "❤️ 🧡 💛 💚 💙 💜 🖤 🤍 💔 💕 💖 💘 💯 💢 💥 💫 💦 💤 🔥 ✨ ⭐ 🌟 ⚡ 🌈 ✅ ❌ ❓ ❗ ⚠️ 🚫 ♻️ ➕ ➖ ➡️ ⬅️ ⬆️ ⬇️ 🔴 🟢 🔵 🟡 ⚫ ⚪ 🔔 🔕 💬 💭 🎵",
    "🐶 🐱 🐭 🐹 🐰 🦊 🐻 🐼 🐨 🐯 🦁 🐮 🐷 🐸 🐵 🐔 🐧 🐦 🦆 🦉 🐺 🐴 🦄 🐝 🦋 🐌 🐞 🐢 🐍 🐙 🦀 🐠 🐬 🐳 🦈 🐊 🌵 🌲 🌴 🌱 🍀 🌹 🌻 🌸 🌍 🌙 ☀️ ❄️",
    "🍎 🍌 🍉 🍇 🍓 🍒 🍍 🥥 🥑 🍅 🌽 🥕 🍞 🥐 🧀 🍳 🥓 🍔 🍟 🍕 🌭 🥪 🌮 🥗 🍝 🍜 🍣 🍚 🍗 🍖 🍿 🍩 🍪 🎂 🍰 🍫 🍬 🍭 🍦 ☕ 🍵 🥤 🍺 🍻 🍷 🥂 🍹 🍽️",
    "🚗 🚕 🚌 🏍️ 🚲 🚚 🚜 🚓 🚑 🚒 ✈️ 🚀 🚁 🚂 ⛵ 🚢 🏠 🏢 🏥 🏫 🏖️ ⛰️ 🗺️ 🧭 ⚽ 🏀 🏐 🏈 🎾 🏓 🥊 🏊 🚴 🏆 🥇 🥈 🥉 🎮 🎲 🎸 🎹 🎤 🎧 🎨 🎬 🎉 🎁 🎈",
    "💻 🖥️ ⌨️ 🖱️ 🖨️ 📱 ☎️ 📷 🎥 📺 💾 💿 🔋 🔌 💡 🔦 🔑 🔒 🔓 🔨 🔧 🪛 ⚙️ 🧰 🧲 🔍 📌 📍 📎 ✂️ 📏 ✏️ 🖊️ 📝 📖 📚 📁 📂 📅 📊 📈 📉 📧 📦 💰 💳 ⏰ ⌛",
]


def main():
    font = ImageFont.truetype(FONT, 109, layout_engine=ImageFont.Layout.RAQM)
    sheet = Image.new("RGBA", (CELL * 16, CELL * 3 * len(GROUPS)))
    lines = []
    for group, text in enumerate(GROUPS):
        emoji = text.split()
        assert len(emoji) == PER_GROUP, (group, len(emoji))
        assert len(set(emoji)) == PER_GROUP, group
        for i, item in enumerate(emoji):
            picture = Image.new("RGBA", (136, 136))
            ImageDraw.Draw(picture).text((0, 4), item, font=font, embedded_color=True)
            box = picture.getbbox()
            assert box, item
            picture = picture.crop(box)
            side = max(picture.size)
            square = Image.new("RGBA", (side, side))
            square.paste(picture, ((side - picture.width) // 2, (side - picture.height) // 2))
            square = square.resize((CELL - 4, CELL - 4), Image.LANCZOS)
            sheet.paste(square, (i % 16 * CELL + 2, (group * 3 + i // 16) * CELL + 2))
            units = item.encode("utf-16-le")
            lines.append('    L"%s",' % "".join("\\x%04x" % int.from_bytes(units[n:n + 2], "little") for n in range(0, len(units), 2)))
    sheet.quantize(256, Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE).save(OUT / "emoji.png", optimize=True)
    (OUT / "emoji.h").write_text("""/*
 * PROJECT:     RVW OS Explorer
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Characters of the emoji window, in the order of emoji.png. Made by media/graphics/branding/rvw/emoji.py
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#pragma once

#define EMOJI_GROUPS    %d
#define EMOJI_PER_GROUP %d
#define EMOJI_CELL      %d

static const WCHAR *const g_Emoji[EMOJI_GROUPS * EMOJI_PER_GROUP] =
{
%s
};
""" % (len(GROUPS), PER_GROUP, CELL, "\n".join(lines)))


main()
