#!/usr/bin/env python3
"""Fetch Lucide rounded icons and build the OrangeFox floating-nav assets.

The recovery theme consumes SVG natively, so action icons stay vector (crisp at
every density).  The nav tabs and the dock are also emitted as PNGs because the
theme resources for those want raster surfaces.

Run from the root of the bootable/recovery checkout:
    python3 scripts/fetch-rounded-icons.py
"""
from __future__ import annotations

import re
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image, ImageDraw

try:
    import cairosvg
except ImportError:  # pragma: no cover - helpful message for CI
    cairosvg = None

ROOT = Path(__file__).resolve().parents[1]
IMAGES = ROOT / "gui/theme/portrait_hdpi/images"
LUCIDE = "https://raw.githubusercontent.com/lucide-icons/lucide/main/icons/{}.svg"
STROKE = "#FFFFFF"
STROKE_WIDTH = "2.2"

# target SVG relative to IMAGES, Lucide name, rendered width/height
SVG_TARGETS = {
    "SVG/Icons/folder.svg": ("folder", 24, 24),
    "SVG/Icons/delete.svg": ("trash", 24, 24),
    "SVG/Icons/archive.svg": ("archive", 24, 24),
    "SVG/Icons/hard_disk.svg": ("hard-drive", 24, 24),
    "SVG/ActionBar/settings.svg": ("settings", 60, 60),
    "SVG/Dialog/arrow_r.svg": ("chevron-right", 24, 24),
    "SVG/NavPanel/files.svg": ("folder", 60, 60),
    "SVG/NavPanel/files_d.svg": ("folder", 60, 60),
    "SVG/NavPanel/bup.svg": ("archive", 60, 60),
    "SVG/NavPanel/wipe.svg": ("eraser", 60, 60),
    "SVG/NavPanel/wipe_d.svg": ("eraser", 60, 60),
    "SVG/NavPanel/menu.svg": ("settings", 60, 60),
}

# PNG nav tabs: output name, Lucide name
PNG_TARGETS = {
    "nav_files.png": "folder",
    "nav_backup.png": "archive",
    "nav_wipe.png": "eraser",
    "nav_menu.png": "settings",
}

NAV_DIR = IMAGES / "Default/NavPanel"


def curl_text(url: str) -> str:
    return subprocess.check_output(["curl", "-fsSL", "--max-time", "30", url], text=True)


def rounded_svg(name: str, width: int, height: int) -> str:
    raw = curl_text(LUCIDE.format(name))
    body = raw.split(">", 1)[1].rsplit("</svg>", 1)[0]
    # Drop any width/height/XML declaration already present; we set our own.
    body = re.sub(r"<title>.*?</title>", "", body, flags=re.S)
    return (
        '<?xml version="1.0" encoding="utf-8"?>\n'
        '<svg xmlns="http://www.w3.org/2000/svg" '
        f'width="{width}" height="{height}" viewBox="0 0 24 24" '
        'fill="none" stroke="#FFFFFF" stroke-width="2.2" '
        'stroke-linecap="round" stroke-linejoin="round">\n'
        f'{body.strip()}\n</svg>\n'
    )


def write_svg(rel: str, name: str, width: int, height: int) -> None:
    dest = IMAGES / rel
    dest.parent.mkdir(parents=True, exist_ok=True)
    dest.write_text(rounded_svg(name, width, height), encoding="utf-8")
    print(f"svg  {rel}  <- {name}.svg ({width}x{height})")


def write_png_icon(name: str, lucide: str) -> None:
    if cairosvg is None:
        raise SystemExit("cairosvg is required to rasterise the nav tab icons")
    dest = NAV_DIR / name
    dest.parent.mkdir(parents=True, exist_ok=True)
    cairosvg.svg2png(bytestring=rounded_svg(lucide, 60, 60).encode(), write_to=str(dest))
    print(f"png  {dest.relative_to(IMAGES)}  <- {lucide}.svg (60x60)")


def rounded_rect_png(dest: Path, w: int, h: int, radius: int,
                     fill: str, outline: str | None = None,
                     alpha: int = 255) -> None:
    scale = 4
    img = Image.new("RGBA", (w * scale, h * scale), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)
    box = (0, 0, w * scale - 1, h * scale - 1)
    if outline:
        draw.rounded_rectangle(box, radius=radius * scale, fill=fill,
                               outline=outline, width=scale)
    else:
        draw.rounded_rectangle(box, radius=radius * scale, fill=fill)
    img = img.resize((w, h), Image.LANCZOS)
    if alpha != 255:
        a = img.getchannel("A").point(lambda p: p * alpha // 255)
        img.putalpha(a)
    dest.parent.mkdir(parents=True, exist_ok=True)
    img.save(dest)
    print(f"png  {dest.relative_to(IMAGES)}  ({w}x{h})")


def main() -> int:
    for rel, (name, width, height) in SVG_TARGETS.items():
        write_svg(rel, name, width, height)
    for name, lucide in PNG_TARGETS.items():
        write_png_icon(name, lucide)

    # 1080px-wide floating capsule: 984x216, fully rounded ends.
    rounded_rect_png(NAV_DIR / "nav_pill_dock.png", 984, 216, 108,
                     "#1D1E26", "#3A3B48")
    # Active tab capsule.
    rounded_rect_png(NAV_DIR / "nav_pill_active.png", 192, 96, 48,
                     "#2E303D", "#3A3B48")
    # Touch/hover highlight for a nav item.
    rounded_rect_png(NAV_DIR / "nav_pill_hl.png", 200, 168, 36,
                     "#2E303D", alpha=190)

    print(f"done: {len(SVG_TARGETS)} SVG + {len(PNG_TARGETS) + 3} PNG assets")
    return 0


if __name__ == "__main__":
    sys.exit(main())
