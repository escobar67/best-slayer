"""Reperes sagittaux deduits des contours de profil (extrema successifs de la silhouette) : plus fiables que le releve
a l'oeil sur grille. Renvoie {nom: (x, y)} en pixels de la reference."""
import json, numpy as np, sys
sys.path.insert(0, __file__.rsplit('/', 1)[0]); import v7lib as L
def reperes(cote):
    ct = np.array(json.load(open(L.W7 + '/contours.json'))[cote], float)
    y = ct[:, 1]; x = ct[:, 0] * (1 if cote == 'D' else -1)             # x croissant = vers l'avant
    # ecarte les meches isolees du haut (sauts > 8 px) puis lisse
    n = len(x); i0 = n // 6 + int(np.argmax(x[n // 6: n // 2]))          # pointe du nez : maximum du tiers haut
    for i in range(i0 - 1, -1, -1):
        if abs(x[i] - x[i + 1]) > 8: x[i] = x[i + 1]
    for i in range(i0 + 1, n):
        if abs(x[i] - x[i - 1]) > 8: x[i] = x[i - 1]
    k = np.exp(-(np.arange(-4, 5) / 2.0) ** 2); k /= k.sum(); xs = np.convolve(np.pad(x, 4, 'edge'), k, 'valid')
    def ext(i0, i1, mode): i = i0 + (np.argmax(xs[i0:i1]) if mode == 'max' else np.argmin(xs[i0:i1])); return i
    def iy(v): return int(np.argmin(abs(y - v)))
    it = ext(0, len(xs) // 2, 'max'); out = {'nez_pointe': it}
    out['nasion'] = ext(0, it, 'min')   # premier point de peau visible sous les meches : nasion a +/- 10 px
    out['sous_nez'] = ext(it, iy(y[it] + 95), 'min')
    out['levre_haut'] = ext(out['sous_nez'], iy(y[out['sous_nez']] + 75), 'max')
    out['stomion'] = ext(out['levre_haut'], iy(y[out['levre_haut']] + 55), 'min')
    out['levre_bas'] = ext(out['stomion'], iy(y[out['stomion']] + 45), 'max')
    out['mentolabial'] = ext(out['levre_bas'], iy(y[out['levre_bas']] + 80), 'min')
    out['pogonion'] = ext(out['mentolabial'], iy(y[out['mentolabial']] + 110), 'max')
    out['menton'] = len(xs) - 1
    for t, n in ((0.42, 'arete_nez'), (0.74, 'dos_nez')): out[n] = iy(y[out['nasion']] + t * (y[it] - y[out['nasion']]))
    sg = 1 if cote == 'D' else -1
    return {n: (float(xs[i] * sg), float(y[i])) for n, i in out.items()}
if __name__ == '__main__':
    for c in 'DG': print(c, {n: (round(a), round(b)) for n, (a, b) in reperes(c).items()})
