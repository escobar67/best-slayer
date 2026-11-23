"""Assemble des captures en une planche (grille), pour comparer des rafales d'effets d'un coup d'œil.

    python3 tools/qa/planche.py sortie.jpg cols largeur image1.jpg image2.jpg ...
"""
import sys
from PIL import Image

out, cols, width = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
files = sys.argv[4:]
ims = [Image.open(f) for f in files]
h = round(width * ims[0].height / ims[0].width)
rows = (len(ims) + cols - 1) // cols
sheet = Image.new("RGB", (cols * width, rows * h))
for i, im in enumerate(ims):
    sheet.paste(im.resize((width, h), Image.LANCZOS), ((i % cols) * width, (i // cols) * h))
sheet.save(out, quality=85)
