"""Pose le repère sur les cadres de foule.py, avec ses vraies mâchoires. PIL. Aperçu, pas une capture du moteur.
Usage : python3 planche_foule.py <marque.jsonl> <dossier des rendus> <sortie.jpg> <rayon min> <rayon max> (BSLockMark.cpp)"""
import json, math, sys
from PIL import Image, ImageDraw
MARKS, DIR, OUT = sys.argv[1:4]
marks = [m for m in map(json.loads, open(MARKS)) if m["mark"] == "tenue"]
W, H = 1920, 1080
# Caméra et cible de foule.py ; point visé d'un Faucheur : 1,03 m
CAM, PITCH, FOV, TARGET = (1.1, -3.85, 2.3), math.radians(-8), math.radians(70), (0.4, 8.0, 1.03)
x, z = TARGET[1] - CAM[1], TARGET[2] - CAM[2]
depth = x * math.cos(PITCH) + z * math.sin(PITCH); half = math.tan(FOV / 2)
cx = W / 2 * (1 + (TARGET[0] - CAM[0]) / (depth * half * W / H)); cy = H / 2 * (1 - (z * math.cos(PITCH) - x * math.sin(PITCH)) / (depth * half))
radius = min(max(0.9 / (depth * half) * H / 2 * 0.62, float(sys.argv[4])), float(sys.argv[5]))
sheet = Image.new("RGB", (W, 2 * 608 + 12), (12, 14, 18))
for k, ground in enumerate(("neige", "braise")):
    im = Image.open(f"{DIR}/foule_{ground}.png").convert("RGBA").resize((W, H), Image.LANCZOS)
    big = Image.new("RGBA", (W * 2, H * 2), (0, 0, 0, 0)); d = ImageDraw.Draw(big)
    for rim, color in ((True, (8, 12, 18, 215)), (False, (236, 230, 218, 255))):
        for m in marks:
            if bool(m["rim"]) == rim:
                g = radius / m["r"]; d.polygon([(2 * (cx + a * g), 2 * (cy + b * g)) for a, b in m["poly"]], fill=color)
    im.alpha_composite(big.resize((W, H), Image.LANCZOS))
    # Bande centrale, à la taille de l'écran
    sheet.paste(im.crop((0, 236, W, 844)).convert("RGB"), (0, k * 620))
sheet.save(OUT, quality=74, optimize=True)
