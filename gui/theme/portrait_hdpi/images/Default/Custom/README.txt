Custom recovery artwork
=======================

Everything in this folder is a drop-in override. No rebuild script is needed
unless you change icon geometry.

1. Wallpaper / custom picture
   - Replace:  Default/Custom/background.png
   - Size:     1080 x 2400 px, PNG (RGBA or RGB)
   - Keep the file name. Any picture works; it is drawn behind every page.
   - Dimming:  Settings > Recovery wallpaper > drag the rainbow slider
               (0-90%). The value is remembered across reboots.
   - Turn it off: same page, choose "Off" (or set custom_bg=0 in
     resources/vars.xml). The theme then falls back to the solid #181825
     background.

2. Floating navigation icons (bottom dock)
   - Folder:  Default/NavPanel/nav_files.png
   - Backup:  Default/NavPanel/nav_backup.png
   - Wipe:    Default/NavPanel/nav_wipe.png
   - Menu:    Default/NavPanel/nav_menu.png
   - 60 x 60 px, white glyph on transparent background. The theme tints them
     (#B4BEFE active, #A6ADC8 inactive), so keep them white.

3. Vector icons used across the UI
   - Location: ../../SVG/...
   - White stroke, transparent fill, 2 px round caps. The theme tint decides
     the final colour (palette in themes/style.xml).
   - Regenerate the bundled Lucide set with:
         python3 scripts/fetch-rounded-icons.py

4. Slider
   - The confirm slider is a web-style track: SVG/Controls/slider_classic.svg
     is the dark groove, SVG/Controls/slider_used.svg is the rainbow fill and
     the knobs live in handle.svg / handle_h.svg / handle_h_classic.svg.
   - Those four files keep their own colours (no tint), so you can recolour
     them freely.

5. Palette
   - themes/style.xml and themes/styles/*.xml hold the colours:
     background #181825, cards #1D1E26, elevated #2E303D,
     accent #B4BEFE, secondary text #A6ADC8, primary text #CDD6F4.
