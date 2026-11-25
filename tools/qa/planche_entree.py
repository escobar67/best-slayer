"""Planche contact d'une séquence d'arrivée / mort / relève (images de tools/qa/capture_entrance.gd).
python3 tools/qa/planche_entree.py <héros> <arrivee|mort|releve|reapparition> [34] [durée_s]
Écrit production/qa/evidence/entree-<héros>-<séquence>[-34]-planche-2026-11-25.png (4 colonnes, recadré sur le héros)
et convertit les images séparées en JPEG."""
import glob, os, re, sys
from PIL import Image, ImageDraw

DATE = "2026-11-25"
EV = os.path.join(os.path.dirname(__file__), "..", "..", "production", "qa", "evidence")


def main():
    hero, part = sys.argv[1], sys.argv[2]
    view = sys.argv[3] if len(sys.argv) > 3 and sys.argv[3] != "dos" else ""
    total = float(sys.argv[4]) if len(sys.argv) > 4 else 0.0
    suffix = f"-{view}" if view else ""
    files = glob.glob(os.path.join(EV, f"entree-{hero}-{part}{suffix}-[0-9]*-{DATE}.png"))
    files += glob.glob(os.path.join(EV, f"entree-{hero}-{part}{suffix}-[0-9]*-{DATE}.jpg"))
    files.sort(key=lambda f: int(re.search(rf"{part}{suffix}-(\d+)-", f).group(1)))
    if not files:
        sys.exit("aucune image")
    tiles = []
    for f in files:
        im = Image.open(f).convert("RGB")
        w, h = im.size
        # Recadrage centré sur le héros (moitié de l'image), puis réduction
        box = (int(w * 0.22), int(h * 0.1), int(w * 0.78), int(h * 0.96))
        tiles.append(im.crop(box).resize((480, 414)))
    cols = 4
    rows = (len(tiles) + cols - 1) // cols
    sheet = Image.new("RGB", (cols * 480, rows * 414 + 40), (18, 18, 22))
    d = ImageDraw.Draw(sheet)
    d.text((10, 12), f"{hero} - {part}{suffix} - {len(tiles)} images regulieres (camera de jeu) - {DATE}", fill=(230, 230, 230))
    n = len(tiles)
    for i, t in enumerate(tiles):
        x, y = (i % cols) * 480, 40 + (i // cols) * 414
        sheet.paste(t, (x, y))
        label = f"{i + 1}/{n}" + (f"  t = {(total + 0.25) * i / (n - 1):.2f} s" if total else "")
        d.rectangle((x, y, x + 150, y + 20), fill=(0, 0, 0))
        d.text((x + 6, y + 4), label, fill=(255, 255, 255))
    out = os.path.join(EV, f"entree-{hero}-{part}{suffix}-planche-{DATE}.png")
    # Palette de 256 couleurs : la planche reste lisible et pèse quatre fois moins
    sheet.quantize(colors=256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.FLOYDSTEINBERG).save(out, optimize=True)
    # Images séparées en JPEG (le PNG de 960 x 540 pesait 0,6 Mo)
    for f in files:
        if f.endswith(".png"):
            Image.open(f).convert("RGB").save(f[:-4] + ".jpg", quality=86)
            os.remove(f)
    print(out)


main()
