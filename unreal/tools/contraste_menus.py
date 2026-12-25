#!/usr/bin/env python3
"""Contraste de chaque texte des écrans, mesuré sur le fond qu'il a vraiment derrière lui.

Rejoue les dessins notés par les tests cloud ; juste avant chaque texte, lit les pixels sous ses lettres :
	BS_MENU_DUMP=/tmp/menus bash unreal/tools/cloud-tests/run.sh menus
	python3 unreal/tools/contraste_menus.py /tmp/menus [--pvp] [--fond capture.png] [écran…]
Mesure : rapport WCAG avec la médiane du fond et avec son dixième le plus gênant. Seuil : 4,5, ou 3 pour un grand texte
(24 px, 19 px en gras) ; le dixième gênant a droit à deux tiers du seuil. L'ombre portée des lettres n'est pas comptée.
Un texte recouvert ensuite par une fenêtre ou presque éteint n'est pas jugé.
"""
import argparse
import collections
import json
import multiprocessing
import pathlib

import numpy as np
from PIL import Image

import menu_previews
import pvp_previews

menu_previews.SS = pvp_previews.SS = 1


def light(rgb):
	c = np.asarray(rgb, dtype=np.float64)
	c = np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)
	return c @ np.array([0.2126, 0.7152, 0.0722])


def ratio(a, b):
	return (max(a, b) + 0.05) / (min(a, b) + 0.05)


def measure(job):
	path, pvp, back = job
	lines = [json.loads(l) for l in path.read_text(encoding="utf-8").splitlines()]
	if pvp:
		p = pvp_previews.Painter(lines[0]["w"], back)
	else:
		p = menu_previews.Painter(lines[0]["w"], back if path.stem.startswith(menu_previews.OVER_GAME) else "")
	out = []
	for i, d in enumerate(lines[1:], 1):
		if d["k"] == "text" and d["t"].strip() and d["c"][3] >= 0.4:
			px = d["px"] * d.get("sc", 1)
			f = p.font(d["f"], px) if not pvp else pvp_previews.ImageFont.truetype(str(pvp_previews.ROOT / f"unreal/BestSlayer/Fonts/{pvp_previews.FONTS[d['f']]}.ttf"), px)
			w = f.getlength(d["t"]) + len(d["t"]) * (d.get("g", 0) if pvp else d["tr"] * px / 1000)
			x = d["x"] - (0 if pvp else (0, w / 2, w)[d["a"]])
			box = [int(max(0, x)), int(max(0, d["y"] - 0.7 * px)), int(x + w), int(d["y"] + 0.12 * px)]
			# Une fenêtre ou un voile posés dessus ensuite : second plan
			covered = any(q["k"] == "box" and q["c"][3] > 0.55 and q["r"][0] <= box[0] and q["r"][1] <= box[1] and q["r"][0] + q["r"][2] >= box[2] and q["r"][1] + q["r"][3] >= box[3] for q in lines[i + 1:])
			under = p.a[box[1]:box[3], box[0]:box[2]] if pvp else np.asarray(p.im.crop(box).convert("RGB"), dtype=np.float32) / 255
			if under.size and not covered:
				a = d["c"][3]
				ink = np.clip(np.array(d["c"][:3]), 0, 1)
				lum = np.sort(light(under.reshape(-1, 3)))
				mid = under.reshape(-1, 3).mean(0)
				own = light(ink * a + mid * (1 - a))
				usual = ratio(own, lum[len(lum) // 2])
				hard = min(ratio(own, lum[int(len(lum) * 0.9)]), ratio(own, lum[int(len(lum) * 0.1)]))
				need = 3.0 if px >= 24 or (px >= 19 and d["f"] in (2, 3)) else 4.5
				if usual < need or hard < need * 2 / 3:
					out.append((path.stem, d["t"], round(px, 1), round(float(usual), 2), round(float(hard), 2), need))
		getattr(p, d["k"])(d)
	return path.stem, sum(1 for d in lines[1:] if d["k"] == "text"), out


def main():
	ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
	ap.add_argument("dump", type=pathlib.Path)
	ap.add_argument("names", nargs="*")
	ap.add_argument("--pvp", action="store_true")
	ap.add_argument("--fond", default="")
	ap.add_argument("--taches", type=int, default=3)
	a = ap.parse_args()
	jobs = [(f, a.pvp, a.fond) for f in sorted(a.dump.glob("*.jsonl")) if not a.names or f.stem in a.names]
	texts, faults = 0, collections.defaultdict(list)
	with multiprocessing.Pool(a.taches) as pool:
		for _, count, bad in pool.imap_unordered(measure, jobs):
			texts += count
			for name, text, px, usual, hard, need in bad:
				faults[text].append((usual, hard, need, px, name))
	for text, seen in sorted(faults.items(), key=lambda kv: min(s[0] / s[2] for s in kv[1])):
		usual, hard, need, px, name = min(seen, key=lambda s: s[0] / s[2])
		print(f"{usual:5.2f} {hard:5.2f} (seuil {need}) {px} px  {text!r}  {name}  x{len(seen)}")
	print(f"{len(jobs)} écrans, {texts} textes, {sum(map(len, faults.values()))} sous le seuil, {len(faults)} textes différents")


if __name__ == "__main__":
	main()
