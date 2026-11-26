#!/usr/bin/env python3
"""Contraste des télégraphes à l'écran (2026-11-26). Lit la sortie de capture_telegraphes.gd (lignes TELE) et les
captures, puis compare pour chaque ennemi la zone de son rectangle entre l'image d'approche (repos) et l'image de
préparation : luminance moyenne, saturation et part de pixels dans la teinte du télégraphe.
Usage : python3 tools/qa/mesure_telegraphes.py <sortie.log> <dossier des captures>"""
import colorsys, re, sys
from PIL import Image

HUES = {"faucheur": 0.02, "tank": 0.02, "tireur": 0.31, "petard": 0.08}


def stats(img, rect, hue):
    x, y, w, h = rect
    crop = img.crop((max(x, 0), max(y, 0), min(x + w, img.width), min(y + h, img.height))).convert("RGB")
    px = list(crop.getdata())
    if not px:
        return 0.0, 0.0, 0.0
    lum = sat = hit = 0.0
    for r, g, b in px:
        hh, ll, ss = colorsys.rgb_to_hls(r / 255, g / 255, b / 255)
        lum += 0.2126 * r + 0.7152 * g + 0.0722 * b
        sat += ss
        dh = min(abs(hh - hue), 1 - abs(hh - hue))
        if dh < 0.05 and ss > 0.45 and ll > 0.25:
            hit += 1
    n = len(px)
    return lum / n, sat / n, 100.0 * hit / n


def main():
    log, folder = sys.argv[1], sys.argv[2]
    rows = {}
    for line in open(log, encoding="utf-8"):
        m = re.match(r"TELE (\S+) (\S+) (\d+) phase=(\S+) t=([\d.]+) dist_m=([\d.]+) rect=(-?\d+),(-?\d+),(\d+),(\d+)", line)
        if m:
            f, kind, iid, phase, t, dist = m.group(1, 2, 3, 4, 5, 6)
            rows.setdefault(f, []).append((kind, iid, phase, float(t), float(dist), tuple(int(v) for v in m.group(7, 8, 9, 10))))
    files = list(rows)
    rest = {r[1]: r for r in rows[files[0]]}
    prep_file = files[-1]
    a = Image.open(f"{folder}/{files[0]}")
    b = Image.open(f"{folder}/{prep_file}")
    print("type      phase   t     dist  taille_px  dLum   dSat   teinte_repos%  teinte_prep%")
    for kind, iid, phase, t, dist, rect in rows[prep_file]:
        l0, s0, h0 = stats(a, rest[iid][5], HUES[kind])
        l1, s1, h1 = stats(b, rect, HUES[kind])
        print(f"{kind:9} {phase:7} {t:4.2f} {dist:5.1f} {rect[2]:4}x{rect[3]:<4} {l1 - l0:+6.1f} {s1 - s0:+6.2f} {h0:12.1f} {h1:12.1f}")


if __name__ == "__main__":
    main()
