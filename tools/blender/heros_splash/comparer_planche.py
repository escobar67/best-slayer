"""Met côte à côte la planche de référence d'un héros et le rendu du modèle dans la même pose (face puis dos).
    python3 comparer_planche.py <planche de contrôle.png> <res> <design/art/concepts/chr_x_poses_v1.png> <x0,x1 face> <x0,x1 dos> <sortie.png> [colonne]
La planche de contrôle vient de `controle_articulations.py … --clips=planche:0 --vues=face,arriere --res=<res>` ; x0,x1 sont
les colonnes (px) de la vue de face bras baissés et de la vue de dos sur la planche de référence. Les deux figures sont
recadrées sur le personnage et ramenées à la même hauteur : ce qui diffère est une différence de silhouette."""
import sys, numpy as np
from PIL import Image
sheet, res, ref, bf, bb, out = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4], sys.argv[5], sys.argv[6]; col = int(sys.argv[7]) if len(sys.argv) > 7 else 0
m = Image.open(sheet).convert('RGB'); R = Image.open(ref).convert('RGB'); th = int(res * 1.3); H = 900
def fig(im, thr=28):
    a = np.asarray(im).astype(int); bg = np.median(a[:6].reshape(-1, 3), 0); d = np.abs(a - bg).max(2) > thr
    ys = np.where(d.any(1))[0]; xs = np.where(d.any(0))[0]; c = im.crop((xs[0] - 4, ys[0] - 4, xs[-1] + 5, ys[-1] + 5)); return c.resize((int(c.width * H / c.height), H), Image.LANCZOS)
tiles = []
for (x0, x1), r in ((map(int, bf.split(',')), 0), (map(int, bb.split(',')), 1)):
    tiles.append(fig(R.crop((x0, 0, x1, R.height)))); tiles.append(fig(m.crop((col * res, 26 + r * th, (col + 1) * res, 26 + (r + 1) * th))))
S = Image.new('RGB', (sum(t.width for t in tiles) + 60, H + 20), (70, 70, 76)); x = 10
for t in tiles: S.paste(t, (x, 10)); x += t.width + 14
S.save(out); print(out, S.size)
