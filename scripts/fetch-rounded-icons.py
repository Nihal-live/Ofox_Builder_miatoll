#!/usr/bin/env python3
"""Build the OrangeFox rounded/hand-drawn icon set and floating-nav assets.

All glyphs come from Lucide (https://lucide.dev, ISC licence) and are rewritten
as white 2px rounded-stroke SVGs so the recovery theme can tint them at runtime.
The original SVG width/height is preserved so existing `scale=` attributes keep
their intended on-screen size.

Run from the root of the bootable/recovery checkout:
    python3 scripts/fetch-rounded-icons.py
"""
from __future__ import annotations

import re
import subprocess
import sys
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
STROKE_WIDTH = "2"
NAV_DIR = IMAGES / "Default/NavPanel"
CUSTOM_DIR = IMAGES / "Default/Custom"

# theme SVG path -> Lucide icon name
ICONS = {
    # Action bar
    "SVG/ActionBar/back.svg": "arrow-left",
    "SVG/ActionBar/cancel.svg": "x",
    "SVG/ActionBar/delete.svg": "trash",
    "SVG/ActionBar/edit.svg": "pencil",
    "SVG/ActionBar/encr_dis.svg": "lock",
    "SVG/ActionBar/encr_ena.svg": "lock-open",
    "SVG/ActionBar/flashlight_off.svg": "flashlight-off",
    "SVG/ActionBar/flashlight_on.svg": "flashlight",
    "SVG/ActionBar/menu.svg": "menu",
    "SVG/ActionBar/power_off.svg": "power",
    "SVG/ActionBar/reset.svg": "rotate-ccw",
    "SVG/ActionBar/search.svg": "search",
    "SVG/ActionBar/settings.svg": "settings",
    "SVG/ActionBar/sort.svg": "arrow-up-down",
    "SVG/ActionBar/storage.svg": "hard-drive",
    # Controls / dialogs (chrome such as switch tracks and card backgrounds is
    # intentionally left untouched)
    "SVG/Controls/qa_arrow.svg": "chevron-down",
    "SVG/Dialog/arrow.svg": "chevron-down",
    "SVG/Dialog/arrow_d.svg": "chevron-down",
    "SVG/Dialog/arrow_r.svg": "chevron-right",
    "SVG/Icons/arrow_up.svg": "arrow-up",
    "SVG/Icons/keyboard_arrow_up.svg": "chevron-up",
    # Icons
    "SVG/Icons/addons.svg": "puzzle",
    "SVG/Icons/apps.svg": "layout-grid",
    "SVG/Icons/archive.svg": "archive",
    "SVG/Icons/backup.svg": "database-backup",
    "SVG/Icons/bolt.svg": "zap",
    "SVG/Icons/bookmark.svg": "bookmark",
    "SVG/Icons/boot_splash.svg": "monitor",
    "SVG/Icons/brand_family.svg": "sparkles",
    "SVG/Icons/build.svg": "hammer",
    "SVG/Icons/calendar_add_on.svg": "calendar-plus",
    "SVG/Icons/category.svg": "shapes",
    "SVG/Icons/chat_add_on.svg": "message-square-plus",
    "SVG/Icons/check_list.svg": "list-checks",
    "SVG/Icons/chip.svg": "cpu",
    "SVG/Icons/cloud.svg": "cloud",
    "SVG/Icons/cube.svg": "package",
    "SVG/Icons/delete.svg": "trash",
    "SVG/Icons/developer_board.svg": "circuit-board",
    "SVG/Icons/devices.svg": "smartphone",
    "SVG/Icons/dialpad.svg": "grid-3x3",
    "SVG/Icons/done_all.svg": "check-check",
    "SVG/Icons/drive_file_move.svg": "folder-symlink",
    "SVG/Icons/edit.svg": "pencil",
    "SVG/Icons/file.svg": "file",
    "SVG/Icons/file_copy.svg": "copy",
    "SVG/Icons/files.svg": "files",
    "SVG/Icons/floppy.svg": "save",
    "SVG/Icons/folder.svg": "folder",
    "SVG/Icons/folder_managed.svg": "folder-cog",
    "SVG/Icons/format_color.svg": "palette",
    "SVG/Icons/gesture.svg": "hand",
    "SVG/Icons/group.svg": "users",
    "SVG/Icons/hard_disk.svg": "hard-drive",
    "SVG/Icons/help.svg": "circle-question-mark",
    "SVG/Icons/hide_image.svg": "image-off",
    "SVG/Icons/home_repair_service.svg": "wrench",
    "SVG/Icons/image.svg": "image",
    "SVG/Icons/info.svg": "info",
    "SVG/Icons/key.svg": "key-round",
    "SVG/Icons/keyboard.svg": "keyboard",
    "SVG/Icons/link.svg": "link",
    "SVG/Icons/lockscreen.svg": "lock",
    "SVG/Icons/mobile.svg": "smartphone",
    "SVG/Icons/mobile_wrench.svg": "smartphone",
    "SVG/Icons/new_folder.svg": "folder-plus",
    "SVG/Icons/open_in_browser.svg": "external-link",
    "SVG/Icons/other.svg": "ellipsis",
    "SVG/Icons/overview.svg": "layout-dashboard",
    "SVG/Icons/partitions.svg": "hard-drive",
    "SVG/Icons/pattern.svg": "grid-3x3",
    "SVG/Icons/photo.svg": "image",
    "SVG/Icons/power_off.svg": "power",
    "SVG/Icons/reboot_bootloader.svg": "square-terminal",
    "SVG/Icons/reboot_fastboot.svg": "zap",
    "SVG/Icons/repartition.svg": "split",
    "SVG/Icons/reset_wrench.svg": "wrench",
    "SVG/Icons/restart.svg": "rotate-cw",
    "SVG/Icons/sd_card.svg": "hard-drive",
    "SVG/Icons/shield_toggle.svg": "shield-check",
    "SVG/Icons/statusbar.svg": "panel-top",
    "SVG/Icons/style.svg": "paintbrush",
    "SVG/Icons/terminal.svg": "square-terminal",
    "SVG/Icons/text.svg": "file-text",
    "SVG/Icons/text_compare.svg": "file-diff",
    "SVG/Icons/text_snippet.svg": "scroll-text",
    "SVG/Icons/unarchive.svg": "package-open",
    "SVG/Icons/usb.svg": "usb",
    "SVG/Icons/wand_shine.svg": "wand-sparkles",
    "SVG/Icons/wrench.svg": "wrench",
    "SVG/Info/icon_info.svg": "info",
    # Navigation bar
    "SVG/NavBar/back.svg": "arrow-left",
    "SVG/NavBar/back_pie.svg": "arrow-left",
    "SVG/NavBar/hide.svg": "chevron-down",
    "SVG/NavBar/hide_pie.svg": "chevron-down",
    "SVG/NavBar/home.svg": "house",
    "SVG/NavBar/home_pie.svg": "house",
    "SVG/NavBar/slideout.svg": "panel-left",
    "SVG/NavBar/slideout_pie.svg": "panel-left",
}

# Raster nav tabs: output name, Lucide name
PNG_TARGETS = {
    "nav_files.png": "folder",
    "nav_backup.png": "archive",
    "nav_wipe.png": "eraser",
    "nav_menu.png": "settings",
}


def curl_text(url: str) -> str | None:
    try:
        return subprocess.check_output(
            ["curl", "-fsSL", "--max-time", "30", url], text=True, stderr=subprocess.DEVNULL
        )
    except subprocess.CalledProcessError:
        return None


def rounded_svg(name: str, width: int, height: int, body: str | None = None) -> str | None:
    if body is None:
        raw = curl_text(LUCIDE.format(name))
        if raw is None:
            return None
        body = raw.split(">", 1)[1].rsplit("</svg>", 1)[0]
        body = re.sub(r"<title>.*?</title>", "", body, flags=re.S)
    return (
        '<?xml version="1.0" encoding="utf-8"?>\n'
        '<svg xmlns="http://www.w3.org/2000/svg" '
        f'width="{width}" height="{height}" viewBox="0 0 24 24" '
        f'fill="none" stroke="{STROKE}" stroke-width="{STROKE_WIDTH}" '
        'stroke-linecap="round" stroke-linejoin="round">\n'
        f"{body.strip()}\n</svg>\n"
    )


def target_size(rel: str) -> tuple[int, int]:
    """Match the raster size the theme was designed around.

    Icons use a 24px grid (they are placed with scale=2..3.25), while the
    action bar and navbar glyphs are drawn at their intrinsic size.
    """
    if rel.startswith(("SVG/Icons/", "SVG/Info/", "SVG/Dialog/")):
        return 24, 24
    return 48, 48


def write_icons() -> list[str]:
    missing = []
    for rel, lucide in ICONS.items():
        dest = IMAGES / rel
        if not dest.exists():
            print(f"skip {rel} (not in this theme)")
            continue
        width, height = target_size(rel)
        svg = rounded_svg(lucide, width, height)
        if svg is None:
            missing.append((rel, lucide))
            continue
        dest.write_text(svg, encoding="utf-8")
        print(f"svg  {rel}  <- {lucide}.svg ({width}x{height})")
    return missing


def write_png_icon(name: str, lucide: str) -> bool:
    if cairosvg is None:
        raise SystemExit("cairosvg is required to rasterise the nav tab icons")
    svg = rounded_svg(lucide, 60, 60)
    if svg is None:
        print(f"skip nav png {name} (missing {lucide})")
        return False
    dest = NAV_DIR / name
    dest.parent.mkdir(parents=True, exist_ok=True)
    cairosvg.svg2png(bytestring=svg.encode(), write_to=str(dest))
    print(f"png  {dest.relative_to(IMAGES)}  <- {lucide}.svg (60x60)")
    return True


def rounded_rect_png(dest: Path, w: int, h: int, radius: int,
                     fill: str, outline: str | None = None,
                     alpha: int = 255, opaque: bool = False) -> None:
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
    if opaque:
        # RGB (not RGBA) lets gr_blit skip per-pixel alpha blending, which
        # matters for a full-screen wallpaper.
        img = img.convert("RGB")
    dest.parent.mkdir(parents=True, exist_ok=True)
    img.save(dest)
    print(f"png  {dest.relative_to(IMAGES)}  ({w}x{h})")


def vertical_fade_png(dest: Path, w: int, h: int, color: str = "#181825",
                      start_alpha: int = 215, end_alpha: int = 0) -> None:
    """Top scrim: keeps status/text readable over bright wallpapers."""
    r = int(color[1:3], 16)
    g = int(color[3:5], 16)
    b = int(color[5:7], 16)
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    px = img.load()
    for y in range(h):
        a = start_alpha + (end_alpha - start_alpha) * y // max(1, h - 1)
        for x in range(w):
            px[x, y] = (r, g, b, a)
    if opaque:
        # RGB (not RGBA) lets gr_blit skip per-pixel alpha blending, which
        # matters for a full-screen wallpaper.
        img = img.convert("RGB")
    dest.parent.mkdir(parents=True, exist_ok=True)
    img.save(dest)
    print(f"png  {dest.relative_to(IMAGES)}  ({w}x{h})")


def main() -> int:
    missing = write_icons()
    for name, lucide in PNG_TARGETS.items():
        if not write_png_icon(name, lucide):
            missing.append((f"Default/NavPanel/{name}", lucide))

    # 1080px-wide floating capsule: 984x216, fully rounded ends.
    rounded_rect_png(NAV_DIR / "nav_pill_dock.png", 984, 216, 108,
                     "#1D1E26", "#3A3B48")
    # Active tab capsule.
    rounded_rect_png(NAV_DIR / "nav_pill_active.png", 192, 96, 48,
                     "#2E303D", "#3A3B48")
    # Press highlight: a soft periwinkle glow instead of the old grey chip.
    rounded_rect_png(NAV_DIR / "nav_pill_hl.png", 200, 168, 36,
                     "#B4BEFE", alpha=51)
    # Soft top scrim for wallpaper pages: readable status bar and titles.
    vertical_fade_png(NAV_DIR / "top_scrim.png", 1080, 300)

    # Custom wallpaper placeholder (solid palette background). Never overwrite
    # an existing file: it may be the user's own picture.
    wallpaper = CUSTOM_DIR / "background.png"
    if not wallpaper.exists():
        rounded_rect_png(wallpaper, 1080, 2400, 0, "#181825", opaque=True)

    if missing:
        print("\nmissing on lucide.dev:")
        for rel, name in missing:
            print(f"  {name:24s} for {rel}")
        return 1
    print("\ndone: icons + nav + custom wallpaper placeholder")
    return 0


if __name__ == "__main__":
    sys.exit(main())
