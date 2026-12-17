"""Puts the test pictures on sheets: sheet.py out.png picture..."""
import sys
from PIL import Image
pics = [Image.open(p) for p in sys.argv[2:]]
w, h = pics[0].size
s = Image.new("RGB", (w * 2 + 6, (h + 6) * ((len(pics) + 1) // 2)), (90, 90, 90))
for i, p in enumerate(pics):
    s.paste(p, (i % 2 * (w + 6), i // 2 * (h + 6)))
s.save(sys.argv[1])
