# RVW OS artwork

`rvw-logo.svg` (wide) and `rvw-mark.svg` (square icon) are the RVW OS logo, original work under GPL-2.0-or-later. To change
the logo, replace the two files and run the script. `render.py` writes every image that shows it: the
boot menu logo, the Setup side panel, the About banner, System Properties, the sign-in bitmap, the Start button and the
default wallpaper `RVW Dark.png`.

```sh
pip install cairosvg numpy pillow
python3 media/graphics/branding/rvw/render.py
```

The LiberNT logo is not in this repository: its [policy](../../../../TRADEMARK.md) does not allow it in a modified build.
