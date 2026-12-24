#!/usr/bin/env python3
"""Planche du rempart de Brèche pour la vitrine de la forge, tirée du concept validé lui-même.

	python3 -m venv /tmp/v && /tmp/v/bin/pip install opencv-python-headless
	/tmp/v/bin/python unreal/tools/forge_weapon_breche.py [aperçu.png]

Le modèle du jeu, vu de près, a l'air d'un masque triste, et une reconstruction pierre par pierre perdait l'objet
(relecture 3 du contrôle AAA, U48). L'image du concept (design/art/concepts/wpn_breche_remparts_v2.png) est détourée, puis
mise en relief : chaque point glisse selon sa profondeur, la lumière passe sur la pierre et dans la gemme. Même format que
render_forge_weapons.py : 6 × 4 images de 510 × 720, jouées en aller-retour par BSForgeScreen.cpp.
"""
import pathlib
import sys

import cv2
import numpy as np

ROOT = pathlib.Path(__file__).resolve().parents[2]
CONCEPT = ROOT / "design/art/concepts/wpn_breche_remparts_v2.png"
OUT = ROOT / "unreal/BestSlayer/Data/forge/weapon_breche.png"
COLS, ROWS, W, H = 6, 4, 510, 720
X0, Y0, X1, Y1 = 680, 95, 1100, 750   # la troisième vue du concept
HIGH = 640                            # hauteur de l'arme dans la case
SLIDE = 13.0                          # glissement du point le plus proche (pixels) au bout de la rotation
# Bord intérieur du crochet : la doublure bleue y a la couleur du fond, le contour est relevé à la main
HOOK = [(373, 300), (373, 320), (347, 332.5), (315, 346), (302, 354), (300, 358), (269.5, 378.5), (260, 376), (230, 391), (210, 406), (184, 435),
	(169, 456), (159, 471), (151, 494), (142.5, 499), (137, 520), (136.5, 546), (144, 566), (156.5, 582.5), (149, 606), (137.5, 624.5), (127.5, 624), (114, 614), (90, 599)]


def cutout():
	"""Arme détourée : couleurs nettoyées du fond et opacité."""
	im = cv2.imread(str(CONCEPT))[Y0:Y1, X0:X1]
	b, g, r = (im[..., i].astype(int) for i in range(3))
	lum = (r + g + b) / 3
	ground = (abs(r - g - 10) < 9) & (b - g > 1) & (b - g < 14) & (lum > 60) & (lum < 78)
	mask = np.full(im.shape[:2], cv2.GC_PR_BGD, np.uint8)
	mask[(b - r) > 4] = cv2.GC_PR_FGD
	mask[(r - b) > 22] = cv2.GC_FGD
	mask[ground] = cv2.GC_BGD
	mask[:12], mask[-12:], mask[:, :12], mask[:, -12:] = 0, 0, 0, 0
	cv2.grabCut(im, mask, None, np.zeros((1, 65)), np.zeros((1, 65)), 6, cv2.GC_INIT_WITH_MASK)
	solid = np.isin(mask, (1, 3)).astype(np.uint8)
	# Seules les arcades sont ajourées : tout autre trou est une erreur du détourage
	outer, _ = cv2.findContours(solid, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE)
	full = np.zeros_like(solid)
	cv2.drawContours(full, [max(outer, key=cv2.contourArea)], -1, 1, -1)
	holes = (full == 1) & (solid == 0)
	count, label, stats, _ = cv2.connectedComponentsWithStats(holes.astype(np.uint8), connectivity=4)
	for k in range(1, count):
		x, y, w, h, area = stats[k]
		if area > 250 and y < 310 and x < 230:
			full[label == k] = 0
	# Côté droit du crochet, contour relevé à la main, quatre fois plus fin que le pixel
	fine = cv2.resize(full, None, fx=4, fy=4, interpolation=cv2.INTER_NEAREST)
	near = np.zeros_like(fine)
	cv2.fillPoly(near, [np.int32([(x * 4, y * 4) for x, y in HOOK] + [(360, 2600), (1660, 2600), (1660, 1200)])], 1)
	fine[near == 1] = 0
	inner = np.zeros_like(fine)
	cv2.fillPoly(inner, [np.int32([(x * 4, y * 4) for x, y in HOOK] + [(280, 2320), (400, 1700), (800, 1240)])], 1)
	fine[inner == 1] = 1
	soft = cv2.GaussianBlur(cv2.erode(fine, np.ones((5, 5), np.uint8)).astype(np.float32), (0, 0), 3.2)
	alpha = np.clip(cv2.resize(soft, (im.shape[1], im.shape[0]), interpolation=cv2.INTER_AREA) * 1.25 - 0.12, 0, 1)
	# Le bord porte encore le halo violet du concept : il reprend la couleur de la pierre voisine
	core = cv2.erode((alpha > 0.98).astype(np.uint8), np.ones((3, 3), np.uint8))
	near_core = cv2.dilate(core, np.ones((13, 13), np.uint8))
	clean = cv2.inpaint(im, ((core == 0) & (near_core == 1)).astype(np.uint8), 3, cv2.INPAINT_TELEA)
	# Reflet lavande que le fond du concept laissait sur la pierre du dos : il redevient pierre (la gemme et la doublure sont ailleurs)
	clean = clean.astype(np.float32) / 255
	stone = ((clean[..., 2] > clean[..., 1] - 0.01) & (clean.mean(-1) > 0.33)).astype(np.float32)
	stone[100:300, 285:] = 0
	excess = np.maximum(clean[..., 0] - 0.86 * clean[..., 1], 0) * cv2.GaussianBlur(stone, (0, 0), 2)
	clean[..., 0] -= excess
	return clean, alpha


def relief(rgb):
	"""Profondeur 0..1 : l'arête entre l'arcade et la gemme vient vers nous, le dos et la doublure s'éloignent."""
	h, w = rgb.shape[:2]
	y, x = np.mgrid[0:h, 0:w].astype(np.float32)
	ridge = np.interp(y, [0, 60, 300, 420, 620], [300, 268, 262, 150, 90]).astype(np.float32)
	depth = 1 - np.clip(np.abs(x - ridge) / np.where(x < ridge, 270, 210), 0, 1) ** 1.6
	lining = ((rgb[..., 0] - rgb[..., 2]) > 0.02) & (y > 300)
	return cv2.GaussianBlur(depth - 0.45 * cv2.GaussianBlur(lining.astype(np.float32), (0, 0), 9), (0, 0), 7)


def main():
	rgb, alpha = cutout()
	ys, xs = np.where(alpha > 0.5)
	k = HIGH / (ys.max() - ys.min())
	big = lambda a, how: cv2.resize(a, None, fx=k, fy=k, interpolation=how)
	depth = big(relief(rgb), cv2.INTER_LINEAR)
	gem = ((rgb[..., 0] - rgb[..., 1]) > 0.10).astype(np.float32)
	gem[:, :285], gem[:130], gem[262:] = 0, 0, 0
	gem = big(cv2.GaussianBlur(gem, (0, 0), 1.5), cv2.INTER_LINEAR)
	premul = big(np.dstack([rgb * alpha[..., None], alpha]), cv2.INTER_LANCZOS4)
	premul[..., :3] += 0.55 * (premul[..., :3] - cv2.GaussianBlur(premul[..., :3], (0, 0), 1.3))   # netteté perdue à l'agrandissement
	premul = np.clip(premul, 0, 1)
	h, w = premul.shape[:2]
	cx, cy = (xs.min() + xs.max()) / 2 * k, (ys.min() + ys.max()) / 2 * k
	v, u = np.mgrid[0:H, 0:W].astype(np.float32)
	u, v = np.float32(u - W / 2 + cx), np.float32(v - H / 2 + cy)
	sheet = np.zeros((ROWS * H, COLS * W, 4), np.float32)
	for i in range(COLS * ROWS):
		turn = 2 * i / (COLS * ROWS - 1) - 1
		# Point de départ de chaque pixel, trouvé par itérations : la profondeur se lit là où le point était
		sx = u.copy()
		for _ in range(6):
			near = cv2.remap(depth, sx, v, cv2.INTER_LINEAR, borderMode=cv2.BORDER_REPLICATE) - 0.45
			sx = np.float32(cx + (u - cx) / (1 - 0.035 * turn) - SLIDE * turn * near)
		img = cv2.remap(premul, sx, v, cv2.INTER_CUBIC, borderMode=cv2.BORDER_CONSTANT, borderValue=0)
		stone = cv2.remap(gem, sx, v, cv2.INTER_LINEAR, borderMode=cv2.BORDER_CONSTANT, borderValue=0)[..., None]
		img = np.clip(img, 0, 1)
		# Lumière de la forge : lumière froide en haut, braise dessous, et une nappe qui balaie la pierre
		s, t = (sx - cx) / w, (v - cy) / h
		sweep = np.exp(-((s + 0.45 * t - 0.30 * turn) / 0.16) ** 2)[..., None]
		low = np.clip((t - 0.10) / 0.42, 0, 1)[..., None] ** 1.5
		tone = np.array([0.96, 0.96, 0.95]) * (0.93 + 0.15 * sweep) * (1 + low * np.array([-0.30, -0.12, 0.10]))
		glow = 1 + stone * (0.22 + 0.30 * np.exp(-((s - 0.26 - 0.10 * turn) / 0.05) ** 2)[..., None])
		img[..., :3] = np.minimum(img[..., :3] * tone * glow, img[..., 3:])
		img[..., :3] /= np.maximum(img[..., 3:], 1e-3)
		row, col = i // COLS, i % COLS
		sheet[row * H:(row + 1) * H, col * W:(col + 1) * W] = img
	done = (np.clip(sheet, 0, 1) * 255 + 0.5).astype(np.uint8)
	cv2.imwrite(str(OUT), done, [cv2.IMWRITE_PNG_COMPRESSION, 9])
	if len(sys.argv) > 1:
		cells = [done[(i // COLS) * H:(i // COLS + 1) * H, (i % COLS) * W:(i % COLS + 1) * W].astype(np.float32) for i in (0, 12, 23)]
		cv2.imwrite(sys.argv[1], np.hstack([c[..., :3] * c[..., 3:] / 255 + 30 * (1 - c[..., 3:] / 255) for c in cells]).astype(np.uint8))


main()
