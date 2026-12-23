#!/usr/bin/env python3
"""Screenshot of a rootless Xwayland display: composite every viewable top-level window (the root window itself is blank)."""
import sys
from Xlib import display, X
from PIL import Image
d = display.Display(); root = d.screen().root; rg = root.get_geometry()
canvas = Image.new("RGB", (rg.width, rg.height), (40, 40, 40)); n = 0
kids = list(root.query_tree().children)          # bottom -> top
# dialogs/popups smaller than the screen can sit BELOW the main window in X stacking (cage manages the real stacking): draw them last
def _size(w):
    try: g = w.get_geometry(); return g.width * g.height
    except Exception: return 0
full = rg.width * rg.height
kids = [w for w in kids if _size(w) >= full] + [w for w in kids if _size(w) < full]
for w in kids:
    try:
        a = w.get_attributes()
        if a.map_state != X.IsViewable: continue
        g = w.get_geometry()
        raw = w.get_image(0, 0, g.width, g.height, X.ZPixmap, 0xffffffff)
        canvas.paste(Image.frombytes("RGB", (g.width, g.height), raw.data, "raw", "BGRX"), (g.x, g.y)); n += 1
    except Exception as e:
        pass
canvas.save(sys.argv[1]); print("saved", sys.argv[1], canvas.size, "windows:", n)
