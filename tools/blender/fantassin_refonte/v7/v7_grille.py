"""Recadre une image avec une grille graduee (coordonnees de l'image d'origine) pour relever les reperes a l'oeil."""
import sys
from PIL import Image, ImageDraw
def grille(src, box, out, pas=20, zoom=2, pts=None):
    im = Image.open(src).convert('RGB').crop(box); im = im.resize((im.width * zoom, im.height * zoom), Image.LANCZOS)
    d = ImageDraw.Draw(im)
    x0, y0 = box[0], box[1]
    for x in range((x0 // pas + 1) * pas, box[2], pas):
        maj = x % (pas * 5) == 0
        d.line([((x - x0) * zoom, 0), ((x - x0) * zoom, im.height)], fill=(255, 255, 0) if maj else (255, 255, 255), width=1)
        if maj or pas * zoom >= 40: d.text(((x - x0) * zoom + 2, 2), str(x), fill=(255, 255, 0))
    for y in range((y0 // pas + 1) * pas, box[3], pas):
        maj = y % (pas * 5) == 0
        d.line([(0, (y - y0) * zoom), (im.width, (y - y0) * zoom)], fill=(255, 255, 0) if maj else (255, 255, 255), width=1)
        if maj or pas * zoom >= 40: d.text((2, (y - y0) * zoom + 2), str(y), fill=(255, 255, 0))
    for n, (x, y) in (pts or {}).items():
        X, Y = (x - x0) * zoom, (y - y0) * zoom
        d.ellipse([X - 4, Y - 4, X + 4, Y + 4], outline=(255, 0, 0), width=2); d.text((X + 6, Y - 6), n, fill=(255, 60, 60))
    im.save(out, quality=90)
if __name__ == '__main__':
    a = sys.argv; grille(a[1], tuple(int(v) for v in a[2].split(',')), a[3], int(a[4]) if len(a) > 4 else 20, int(a[5]) if len(a) > 5 else 2)
