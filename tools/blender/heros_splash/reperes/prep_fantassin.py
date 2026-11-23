"""Référence du visage du Fantassin : la tête de face de la planche `design/art/concepts/chr_fantassin_turnaround_face_dos.png`,
redressée (yeux à l'horizontale) et agrandie 6 fois, puis ses 478 repères MediaPipe.
    python3.12 prep_fantassin.py      (écrit fantassin_ref.png, fantassin.json et fantassin_ref.json à côté de ce fichier)
Pourquoi pas le splash art : la tête y est vue d'en dessous (28°) et tournée (14°). Essayé le 2026-11-23, le visage sortait
allongé, nez tombant. Le splash art sert à juger la ressemblance (coupe, traits, corruption), pas à mesurer."""
import os, sys, json, math, subprocess, numpy as np
from PIL import Image, ImageFilter
ICI = os.path.dirname(os.path.abspath(__file__)); ROOT = os.environ.get("BS_ROOT", os.path.abspath(os.path.join(ICI, "..", "..", "..", "..")))
SRC = os.path.join(ROOT, "design/art/concepts/chr_fantassin_turnaround_face_dos.png"); TMP = os.path.join(ICI, "_fantassin_tmp.json")
subprocess.run([sys.executable, os.path.join(ICI, "detect.py"), SRC, TMP, "360,10,500,140"], check=True)
L = np.array(json.load(open(TMP))); os.remove(TMP); eR, eL = L[468, :2], L[473, :2]; c = (eR + eL) / 2
roll = math.degrees(math.atan2(eL[1] - eR[1], eL[0] - eR[0])); print("tête penchée de %.1f°" % roll)
src = Image.open(SRC).convert("RGB")
im = src.rotate(roll, resample=Image.BICUBIC, center=(float(c[0]), float(c[1])), fillcolor=src.getpixel((372, 8)))
box = (int(c[0] - 75), int(c[1] - 72), int(c[0] + 75), int(c[1] + 78)); im = im.crop(box).resize((900, 900), Image.LANCZOS).filter(ImageFilter.UnsharpMask(radius=4, percent=60, threshold=2))
im.save(os.path.join(ICI, "fantassin_ref.png"))
subprocess.run([sys.executable, os.path.join(ICI, "detect.py"), os.path.join(ICI, "fantassin_ref.png"), os.path.join(ICI, "fantassin.json")], check=True)
L = np.array(json.load(open(os.path.join(ICI, "fantassin.json"))))
d = dict(planche=dict(eyeR=[float(x) for x in eR], eyeL=[float(x) for x in eL]), eyeR=L[468, :2].tolist(), eyeL=L[473, :2].tolist(), nose=float(L[2, 1]), mouth=float((L[13, 1] + L[14, 1]) / 2), chin=float(L[152, 1]),
         chin_planche=float(c[1] + (L[152, 1] - (L[468, 1] + L[473, 1]) / 2) / 6.0))
json.dump(d, open(os.path.join(ICI, "fantassin_ref.json"), "w"), indent=1); print(d)
