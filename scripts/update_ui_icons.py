#!/usr/bin/env python3
"""
Download Lucide SVG icons and convert to PNG with rounded styling for OrangeFox UI.
Uses cairosvg and Pillow (no ImageMagick needed).
"""
import os
import sys
import subprocess
import shutil
from pathlib import Path

# Lucide icons to fetch - use correct Lucide names
ICONS = {
    "folder": "folder",
    "trash-2": "trash-2",  # Lucide uses trash-2
    "archive": "archive",
    "hard-drive": "hard-drive",
    "settings": "settings",
    "chevron-right": "chevron-right"
}

# Target dimensions (based on existing nav icons ~72x72)
TARGET_SIZE = 72
STROKE_WIDTH = 2.2
STROKE_COLOR = "#FFFFFF"

LUCIDE_BASE = "https://raw.githubusercontent.com/lucide-icons/lucide/main/icons"

try:
    import cairosvg
except ImportError:
    subprocess.run([sys.executable, "-m", "pip", "install", "cairosvg"], check=True)
    import cairosvg

from PIL import Image, ImageDraw, ImageFilter

def download_svg(icon_name, output_dir):
    """Download SVG from Lucide GitHub."""
    url = f"{LUCIDE_BASE}/{icon_name}.svg"
    output_path = output_dir / f"{icon_name}.svg"
    try:
        result = subprocess.run(
            ["curl", "-fsSL", url, "-o", str(output_path)],
            capture_output=True, timeout=30
        )
        if result.returncode == 0 and output_path.exists() and output_path.stat().st_size > 100:
            print(f"  ✓ Downloaded {icon_name}.svg")
            return True
        else:
            print(f"  ✗ Failed to download {icon_name}.svg (HTTP {result.returncode})")
            return False
    except Exception as e:
        print(f"  ✗ Error downloading {icon_name}.svg: {e}")
        return False

def convert_svg_to_png(svg_path, png_path, size=TARGET_SIZE):
    """Convert SVG to PNG using cairosvg."""
    try:
        cairosvg.svg2png(url=str(svg_path), write_to=str(png_path),
                         output_width=size, output_height=size)
        return True
    except Exception as e:
        print(f"    cairosvg error: {e}")
        return False

def add_white_stroke(png_path, size=TARGET_SIZE, stroke_width=STROKE_WIDTH):
    """Add white stroke to PNG using Pillow."""
    try:
        img = Image.open(png_path).convert("RGBA")

        # Create a slightly larger canvas for the stroke
        pad = int(stroke_width) + 2
        new_size = size + 2 * pad
        canvas = Image.new("RGBA", (new_size, new_size), (0, 0, 0, 0))

        # Create stroke by dilating the alpha channel
        alpha = img.split()[-1]
        # Blur the alpha to create stroke
        stroke_alpha = alpha.filter(ImageFilter.GaussianBlur(radius=stroke_width))
        # Threshold to make it binary
        stroke_alpha = stroke_alpha.point(lambda x: 255 if x > 10 else 0)

        # Create stroke image (white with the dilated alpha)
        stroke_img = Image.new("RGBA", img.size, (255, 255, 255, 255))
        stroke_img.putalpha(stroke_alpha)

        # Paste stroke on canvas first (centered)
        canvas.paste(stroke_img, (pad, pad), stroke_img)
        # Paste original on top
        canvas.paste(img, (pad, pad), img)

        # Resize back to target size
        canvas = canvas.resize((size, size), Image.Resampling.LANCZOS)
        canvas.save(png_path, "PNG")
        return True
    except Exception as e:
        print(f"    Pillow stroke error: {e}")
        # Fallback: just ensure correct size
        try:
            img = Image.open(png_path).convert("RGBA")
            img = img.resize((size, size), Image.Resampling.LANCZOS)
            img.save(png_path, "PNG")
            return True
        except Exception as e2:
            print(f"    Resize fallback error: {e2}")
    return False

def generate_pill_dock(output_path, width=984, height=216, fill_color="#1D1E26", border_color="#3A3B48", border_width=1, radius=108):
    """Generate floating pill dock PNG using Pillow."""
    try:
        img = Image.new("RGBA", (width, height), (0, 0, 0, 0))
        draw = ImageDraw.Draw(img)

        # Parse colors
        def parse_color(c):
            c = c.lstrip('#')
            if len(c) == 6:
                return tuple(int(c[i:i+2], 16) for i in (0, 2, 4)) + (255,)
            elif len(c) == 8:
                return tuple(int(c[i:i+2], 16) for i in (0, 2, 4, 6))
            return (0, 0, 0, 255)

        fill = parse_color(fill_color)
        border = parse_color(border_color)

        # Draw rounded rectangle
        draw.rounded_rectangle(
            [border_width//2, border_width//2, width - border_width//2 - 1, height - border_width//2 - 1],
            radius=radius,
            fill=fill,
            outline=border,
            width=border_width
        )

        img.save(output_path, "PNG")
        print(f"  ✓ Generated pill dock: {output_path.name}")
        return True
    except Exception as e:
        print(f"  ✗ Error generating pill dock: {e}")
    return False

def generate_active_pill(output_path, width=192, height=96, fill_color="#2E303D", radius=48):
    """Generate active pill highlight PNG using Pillow."""
    try:
        img = Image.new("RGBA", (width, height), (0, 0, 0, 0))
        draw = ImageDraw.Draw(img)

        def parse_color(c):
            c = c.lstrip('#')
            if len(c) == 6:
                return tuple(int(c[i:i+2], 16) for i in (0, 2, 4)) + (255,)
            elif len(c) == 8:
                return tuple(int(c[i:i+2], 16) for i in (0, 2, 4, 6))
            return (0, 0, 0, 255)

        fill = parse_color(fill_color)

        draw.rounded_rectangle(
            [0, 0, width - 1, height - 1],
            radius=radius,
            fill=fill
        )

        img.save(output_path, "PNG")
        print(f"  ✓ Generated active pill: {output_path.name}")
        return True
    except Exception as e:
        print(f"  ✗ Error generating active pill: {e}")
    return False

def main():
    theme_dir = Path(__file__).resolve().parents[1] / "gui/theme/portrait_hdpi"
    svg_dir = theme_dir / "images" / "SVG" / "Icons"
    navpanel_dir = theme_dir / "images" / "Default" / "NavPanel"

    # Ensure directories exist
    svg_dir.mkdir(parents=True, exist_ok=True)
    navpanel_dir.mkdir(parents=True, exist_ok=True)

    print("=== Downloading Lucide Icons ===")
    for key, icon in ICONS.items():
        download_svg(icon, svg_dir)

    print("\n=== Converting to PNG with white stroke ===")
    for key, icon in ICONS.items():
        svg_path = svg_dir / f"{icon}.svg"
        # Output names match what the theme expects
        output_name = f"nav_{key}.png" if key != "chevron-right" else "nav_chevron_right.png"
        png_path = navpanel_dir / output_name
        if svg_path.exists():
            if convert_svg_to_png(svg_path, png_path):
                add_white_stroke(png_path)
                print(f"  ✓ Converted {icon}.svg -> {png_path.name}")
            else:
                print(f"  ✗ Failed to convert {icon}.svg")

    print("\n=== Generating pill dock & active pill ===")
    generate_pill_dock(navpanel_dir / "nav_pill_dock.png")
    generate_active_pill(navpanel_dir / "nav_pill_active.png")

    # Keep every built-in nav asset available at the same 72px icon scale.
    extra_icons = {"nav_files.png": "folder", "nav_wipe.png": "eraser", "nav_backup.png": "archive", "nav_menu.png": "settings"}
    for output_name, lucide_name in extra_icons.items():
        svg_path = svg_dir / f"{lucide_name}.svg"
        if download_svg(lucide_name, svg_dir) and svg_path.exists():
            if convert_svg_to_png(svg_path, navpanel_dir / output_name, TARGET_SIZE):
                add_white_stroke(navpanel_dir / output_name, TARGET_SIZE)
                print(f"  ✓ Converted {lucide_name}.svg -> {output_name}")

    print("\n=== Done ===")

if __name__ == "__main__":
    main()
