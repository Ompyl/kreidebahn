"""Cuts the Homebrew Channel icon (128x48) out of the title picture of the PC test."""
import os
from PIL import Image
here = os.path.dirname(os.path.abspath(__file__))
t = Image.open(os.path.join(here, "..", "test", "out", "01_title.ppm"))
icon = Image.new("RGB", (128, 48), (16, 19, 21))
icon.paste(t.crop((172, 58, 682, 172)).resize((122, 27), Image.LANCZOS), (3, 2))
car = t.crop((0, 412, 854, 466))
box = Image.eval(car.convert("L"), lambda v: 255 if v > 150 else 0).getbbox()
icon.paste(car.crop((max(0, box[0] - 70), 0, box[2] + 12, 54)).resize((60, 22), Image.LANCZOS), (34, 26))
icon.save(os.path.join(here, "icon.png"))
