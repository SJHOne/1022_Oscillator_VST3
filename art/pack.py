"""Gathers the rendered pieces into art/images, which is built into the plugins. Usage: pack.py rendered_folder"""
import sys, os
from PIL import Image
src = sys.argv[1]; dst = os.path.join(os.path.dirname(os.path.abspath(__file__)), "images"); os.makedirs(dst, exist_ok=True)
def sheet(name, count):
    """All the positions of something that turns, side by side."""
    each = [Image.open(os.path.join(src, "%s%d.png" % (name, i))).convert("RGBA") for i in range(count)]
    w = each[0].width; s = Image.new("RGBA", (w * count, w))
    for i, e in enumerate(each): s.paste(e, (w * i, 0))
    s.save(os.path.join(dst, name + "s.png"), optimize=True)
sheet("knob", 10); sheet("hub", 8)
Image.open(os.path.join(src, "front.png")).convert("RGB").save(os.path.join(dst, "front.jpg"), quality=92)       # twice the size of the window as designed
for n in ("thumb", "lever_up", "lever_down", "button_up", "button_down"): Image.open(os.path.join(src, n + ".png")).save(os.path.join(dst, n + ".png"), optimize=True)
