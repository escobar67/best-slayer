"""Cuit les quatre planches d'usure communes à toutes les arènes, à partir de photos CC0 (voir assets/textures/pbr/LICENCES.md).

  python3 cuire_usure.py <dossier des photos> [fissures] [casse]       (pip install numpy pillow scipy scikit-image)

Le dossier contient les cartes 2K de Poly Haven (cracked_concrete_Displacement.png, rock_boulder_cracked_Displacement.png,
concrete_floor_damaged_01_Diffuse.jpg, rubble_Displacement.png, rubble_Diffuse.jpg) et les archives ambientCG décompressées (Leaking003, Metal053C). Sorties, dans unreal/BestSlayer/SourceAssets/Usure/ :

  relief.png  RG = pente (format DirectX : vert vers le bas de l'image, rien à retourner dans Unreal), B = 0,5 pierre saine ; plus sombre = crasse (jusqu'à 0,35) puis fissure ; plus clair = éclat
  taches.png  R = coulures (le haut de l'image est le départ de l'eau), G = rouille qui perce la peinture, B = taches et auréoles du sol
  casse.png   RG = pente, B = croûte partie (0 = intacte ; plus clair = plus profond), A = 0,5 neutre ; ton de chaque plaque, ombre au pied des bords et joints ouverts
  gravats.png RG = pente, B = ton (0,5 = moyenne) des gravats mis à nu au fond des trous

Toutes se répètent sans couture. Lues par usure.py (matières d'Unreal) et par les aperçus.
"""
import os
import sys

import numpy as np
from PIL import Image
from scipy import ndimage as nd
from scipy.spatial import cKDTree
from skimage.morphology import skeletonize

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.normpath(os.path.join(HERE, "..", "..", "..", "BestSlayer", "SourceAssets", "Usure"))
N = 2048


def grey(path, n=N):
    im = Image.open(path)
    a = np.asarray(im, np.float32)
    a = a[..., 0] if a.ndim == 3 else a
    a = a / (65535.0 if a.max() > 255 else 255.0)
    return np.asarray(Image.fromarray(a).resize((n, n), Image.LANCZOS)) if a.shape != (n, n) else a


def soft(a, s):
    return nd.gaussian_filter(a, s, mode="wrap")


def ramp(a, lo, hi):
    t = np.clip((a - lo) / (hi - lo), 0, 1)
    return t * t * (3 - 2 * t)


def slope(h, gain):
    """Pente d'une hauteur, en (x, y) de la photo ; y vers le haut (OpenGL)."""
    gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 0.5 * gain
    gy = (np.roll(h, 1, 0) - np.roll(h, -1, 0)) * 0.5 * gain
    return -gx, -gy


def creux(h, wide):
    """Profondeur sous la moyenne locale, 1 = les creux les plus marqués."""
    d = soft(h, wide) - soft(h, 0.7)
    return np.clip(d / np.quantile(d, 0.985), 0, 1)


def bruit(cells, seed):
    """Bruit doux qui se répète, centré, écart type 1."""
    g = np.random.default_rng(seed).standard_normal((cells, cells))
    a = soft(np.kron(g, np.ones((N // cells, N // cells))), N / cells * 0.55)
    return (a - a.mean()) / a.std()


CROIX = np.ones((3, 3), int)


def tracer(mask, longueur, seed, large, fort):
    """Une vraie fissure par tracé du scan : ligne continue, fine, qui s'élargit aux croisements et s'amincit jusqu'à disparaître.
    Rend (masque, crasse autour). `large` : demi-largeur en pixels ; `fort` : force des plus courtes et des plus longues."""
    pad = 96
    big = np.pad(mask, pad, mode="wrap")
    line = skeletonize(big)[pad:-pad, pad:-pad]
    label, count = nd.label(line, CROIX)
    size = np.bincount(label.ravel(), minlength=count + 1)
    line &= size[label] >= longueur
    links = nd.convolve(line.astype(int), CROIX, mode="wrap") * line
    ends, cross = links == 2, links >= 4
    # distance au bout, le long de la fissure
    run, front = np.where(ends, 0, 9999), ends
    for step in range(1, 140):
        front = nd.binary_dilation(front, CROIX) & line & (run == 9999)
        if not front.any():
            break
        run[front] = step
    taper = np.where(line, 0.12 + 0.88 * np.clip(run / 130.0, 0, 1), 0)
    node = np.clip(soft(cross.astype(np.float32), 9) * 260, 0, 1)
    width = large * taper * np.clip(1.0 + 0.35 * bruit(64, seed) + 0.22 * bruit(256, seed + 1), 0.35, 1.9) * (1.0 + 1.3 * node)
    power = fort[0] + (fort[1] - fort[0]) * np.clip((size[label] - longueur) / (6.0 * longueur), 0, 1)
    # bords ébréchés : on mesure la distance dans un plan un peu tordu
    y, x = np.mgrid[0:N, 0:N].astype(np.float32)
    x, y = x + 2.2 * bruit(128, seed + 2) + 1.2 * bruit(512, seed + 3), y + 2.2 * bruit(128, seed + 4) + 1.2 * bruit(512, seed + 5)
    d, near = nd.distance_transform_edt(~np.pad(line, pad, mode="wrap"), return_indices=True)
    d = d[pad:-pad, pad:-pad]
    iy, ix = ((k[pad:-pad, pad:-pad] - pad) % N for k in near)
    grab = lambda a: nd.map_coordinates(a, (y, x), order=1, mode="grid-wrap")
    w, p = width[iy, ix], power[iy, ix]
    crack = ramp(grab(w + 1.0 - d), 0.0, 1.8) * grab(p)
    return crack, np.exp(-d / (6.0 + 3.0 * w)) * np.clip(w / large, 0, 1) * p


def plaques(cote, seed, tordu):
    """Plaques anguleuses qui pavent la planche, `cote` par côté : (numéro, distance au bord en pixels, x et y depuis le centre)."""
    rng = np.random.default_rng(seed)
    pas = N / cote
    i, j = np.meshgrid(np.arange(cote), np.arange(cote))
    pts = (np.stack((i, j), -1).reshape(-1, 2) + 0.5 + rng.uniform(-0.46, 0.46, (cote * cote, 2))) * pas % N
    y, x = np.mgrid[0:N, 0:N].astype(np.float32)
    x, y = x + tordu * (bruit(32, seed + 1) + 0.35 * bruit(128, seed + 2)), y + tordu * (bruit(32, seed + 3) + 0.35 * bruit(128, seed + 4))
    q = np.stack((x, y), -1).reshape(-1, 2) % N
    _, near = cKDTree(pts, boxsize=N).query(q, k=2, workers=-1)
    d = (q - pts[near[:, 0]] + N / 2) % N - N / 2
    axe = (pts[near[:, 1]] - pts[near[:, 0]] + N / 2) % N - N / 2
    long = np.maximum(np.linalg.norm(axe, axis=1), 1e-3)
    bord = long / 2 - (d * axe).sum(1) / long   # distance à la médiatrice : un vrai bord droit
    return near[:, 0].reshape(N, N), bord.reshape(N, N).astype(np.float32), d[:, 0].reshape(N, N), d[:, 1].reshape(N, N)


def casse(metres=12.0):
    """Croûte brisée : des plaques manquent par grappes, celles d'à côté ont basculé, une lèvre plus mince borde le trou. Hauteurs en mètres."""
    px = metres / N
    gros, bord, dx, dy = plaques(13, 41, 7.0)
    petit, bord_p, _, _ = plaques(44, 51, 5.0)
    rng = np.random.default_rng(61)
    grappe = bruit(8, 71) + 0.45 * bruit(16, 72)
    par = lambda ids, a: (np.bincount(ids.ravel(), a.ravel()) / np.maximum(np.bincount(ids.ravel()), 1))[ids]
    rang = par(petit, grappe) + 0.55 * rng.standard_normal(petit.max() + 1)[petit] * 0.6 + 0.35 * par(gros, grappe)
    trou = rang > np.quantile(rang, 0.885)
    trou = nd.binary_opening(trou, iterations=3)
    mince = (rang > np.quantile(rang, 0.80)) | nd.binary_dilation(trou, iterations=5)   # seule la peau est partie
    ronge = 2.2 * bruit(256, 81) + 1.4 * bruit(512, 82)
    def signe(m):
        m = np.pad(m, 200, mode="wrap")
        return (nd.distance_transform_edt(m) - nd.distance_transform_edt(~m))[200:-200, 200:-200]
    dans, dans_m = signe(trou), signe(mince)
    loin = np.maximum(-dans, 0)
    fond, peau = ramp(dans + ronge, 0.0, 9.0), ramp(dans_m + ronge, 0.0, 5.0)
    pres = np.exp(-loin / (0.75 / px))                                 # les plaques voisines d'un trou ont bougé
    k = gros.max() + 1
    bx, by, bas, ton = (rng.normal(0, v, k)[gros] for v in (0.050, 0.050, 0.008, 1.0))
    pres_k = par(gros, pres)
    bascule = (bx * dx + by * dy) * px * pres_k + bas * pres_k
    ouvert = ramp(4.2 * pres_k + 0.7 * bruit(128, 83) - bord, 0.0, 2.6) * ramp(pres_k, 0.10, 0.30)   # joint ouvert entre deux plaques
    eclats = ramp(2.2 - bord_p, 0.0, 2.0) * peau * (1 - fond)
    h = (1 - fond) * bascule - 0.016 * peau - 0.050 * fond - 0.030 * ouvert * (1 - fond) - 0.006 * eclats
    h = soft(h, 0.8)
    nx, ny = slope(h, 1.0 / px)
    ombre = np.clip((soft(h, 14) - h) / 0.022, 0, 1)                   # au pied des bords, la lumière entre mal
    clair = np.clip((h - soft(h, 5)) / 0.012, 0, 1)                    # arête vive, pierre fraîche
    a = 0.5 + 0.075 * ton * pres_k * (1 - fond) - 0.42 * ombre - 0.30 * ouvert * (1 - fond) + 0.30 * clair
    b = np.clip(0.38 * peau + 0.62 * fond, 0, 1)
    kn = 1.0 / np.sqrt(nx * nx + ny * ny + 1)
    return np.stack((nx * kn * 0.5 + 0.5, 0.5 - ny * kn * 0.5, b, a), -1), fond.mean(), peau.mean()


def ecrire(nom, a):
    Image.fromarray((np.clip(a, 0, 1) * 255 + 0.5).astype(np.uint8)).save(os.path.join(OUT, nom + ".png"), optimize=True)


def cuire_casse(src):
    a, trous, peau = casse()
    ecrire("casse", a)
    n = 1024
    h = grey(os.path.join(src, "rubble_Displacement.png"), n)
    nx, ny = slope(soft(h, 0.6), 62.0)
    k = 1.0 / np.sqrt(nx * nx + ny * ny + 1)
    f = np.asarray(Image.open(os.path.join(src, "rubble_Diffuse.jpg")).convert("L").resize((n, n), Image.LANCZOS), np.float32) / 255
    f = f ** 2.2 * (0.55 + 0.9 * ramp(h, *np.quantile(h, (0.05, 0.9))))   # les creux entre les cailloux restent sombres
    ecrire("gravats", np.stack((nx * k * 0.5 + 0.5, 0.5 - ny * k * 0.5, 0.5 * f / f.mean()), -1))
    print("trous {:.1%}  peau partie {:.1%}".format(trous, peau))


def cuire_fissures(src):
    h_big, h_rock = (grey(os.path.join(src, k + "_Displacement.png")) for k in ("cracked_concrete", "rock_boulder_cracked"))
    # grandes fissures aux bords émiettés (béton éclaté), puis un réseau plus fin (roche fendue) dans les plaques restées saines
    veins = soft(ramp(creux(h_big, 40), 0.06, 0.60), 9) > 0.19
    big, dirt = tracer(veins, 210, 11, 9.5, (0.70, 1.0))
    # le même réseau, tourné et décalé, comble les plages vides
    more, dust = tracer(np.roll(np.rot90(veins), (700, 420), (0, 1)) & (soft(big, 45) < 0.012), 170, 31, 6.0, (0.55, 0.85))
    big, dirt = np.maximum(big, more), np.maximum(dirt, dust)
    h_rock = np.roll(h_rock, (311, 173), (0, 1))
    seams = (soft(ramp(creux(h_rock, 10), 0.42, 0.95), 5) > 0.17) & (soft(big, 30) < 0.02)
    fine, dust = tracer(seams, 130, 21, 3.6, (0.42, 0.66))
    crack, dirt = np.maximum(big, fine), np.maximum(dirt, 0.6 * dust)
    # éclats : la pierre part par plaques au bord des grandes fissures et par petits trous ailleurs, contour rongé par la roche
    rock = h_rock - soft(h_rock, 60)
    rock /= rock.std()
    near = soft(big, 34)
    field = 1.5 * (near / near.std() - 1.2) * 0.5 + 0.85 * bruit(16, 5) + 0.45 * bruit(64, 7) + 0.40 * rock
    lost = ramp(field, *np.quantile(field, (0.905, 0.918)))
    lost = nd.grey_opening(lost, size=(7, 7), mode="wrap")
    # hauteur : fissure en V, éclat en cuvette à fond de roche cassée, peau de la pierre à peine marquée
    deep = soft(lost, 9) * lost
    height = -1.3 * soft(crack, 1.0) - 0.25 * soft(dirt, 3) - 1.1 * soft(lost, 1.6) - 1.2 * deep + 0.42 * soft(rock, 1.5) * soft(lost, 3) + 0.03 * rock
    nx, ny = slope(height, 5.0)
    k = 1.0 / np.sqrt(nx * nx + ny * ny + 1)
    lost = lost * (0.62 + 0.38 * np.clip(0.5 + 0.3 * rock, 0, 1))
    relief = np.stack((nx * k * 0.5 + 0.5, 0.5 - ny * k * 0.5, np.where(lost > crack, 0.5 + 0.5 * lost, 0.5 - 0.5 * np.maximum(crack, 0.3 * dirt))), -1)
    Image.fromarray((np.clip(relief, 0, 1) * 255 + 0.5).astype(np.uint8)).save(os.path.join(OUT, "relief.png"), optimize=True)

    n = 1024
    run = grey(os.path.join(src, "Leaking003_2K-JPG_Opacity.jpg"), n)
    run = nd.median_filter(run, 3, mode="wrap")   # points isolés du scan
    run = run * ramp(np.linspace(0, 1, n), 0.0, 0.05)[:, None]     # le départ se fond : la planche se répète aussi en hauteur
    c = np.asarray(Image.open(os.path.join(src, "Metal053C_2K-JPG_Color.jpg")).convert("RGB").resize((n, n), Image.LANCZOS), np.float32) / 255
    rust = ramp(c[..., 0] - c[..., 2], 0.10, 0.38)
    f = np.asarray(Image.open(os.path.join(src, "concrete_floor_damaged_01_Diffuse.jpg")).convert("L").resize((n, n), Image.LANCZOS), np.float32) / 255
    f = soft(f, 1.0)
    stain = 1 - np.clip((f - np.quantile(f, 0.02)) / (np.quantile(f, 0.98) - np.quantile(f, 0.02)), 0, 1)
    Image.fromarray((np.stack((run, rust, stain), -1) * 255 + 0.5).astype(np.uint8)).save(os.path.join(OUT, "taches.png"), optimize=True)
    print("fissures {:.1%}  éclats {:.1%}  coulures {:.1%}  rouille {:.1%}  taches {:.2f}".format(crack.mean(), lost.mean(), run.mean(), rust.mean(), stain.mean()))


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    for nom, cuire in (("fissures", cuire_fissures), ("casse", cuire_casse)):
        if nom in (sys.argv[2:] or ("fissures", "casse")):
            cuire(sys.argv[1])
