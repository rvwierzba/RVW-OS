#!/usr/bin/env python3
# PROJECT:     RVW OS artwork
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Render the icon of the messages window: a balloon with three dots
# COPYRIGHT:   Copyright 2026 RVW OS

# Needs cairosvg and Pillow. Normal builds use the checked-in image.

from orbit import save
from render import path

ICON = ('<defs><linearGradient id="g" x2="0" y2="1"><stop stop-color="#5fe07a"/><stop offset="1" stop-color="#12a653"/></linearGradient></defs>'
        '<rect x="3" y="3" width="42" height="42" rx="11" fill="url(#g)"/>'
        '<path d="M15 11h18a6 6 0 0 1 6 6v11a6 6 0 0 1-6 6H24l-7.300 5.600c-.7.5-1.700 0-1.700-.8V34a6 6 0 0 1-6-6V17a6 6 0 0 1 6-6z" fill="#fff"/>'
        '<g fill="#12a653"><circle cx="16.500" cy="22.500" r="{r}"/><circle cx="24" cy="22.500" r="{r}"/><circle cx="31.500" cy="22.500" r="{r}"/></g>')

if __name__ == "__main__":
    save(path("base", "applications", "whatsapp", "res", "whatsapp.ico"), lambda size: ICON.format(r=2.9 if size <= 24 else 2.4))
