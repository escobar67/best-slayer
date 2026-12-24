"""Relève le profil du Rempart v2 de Brèche sur la vue 3 du concept (vitrine de la forge) → rempart_profile.json.

	python3 unreal/tools/blender/rempart_profile.py        (opencv-python et numpy ; pas de Blender)

Contour : le masque de forge_weapon_breche.cutout (celui de la vitrine), creusé côté héros comme l'a demandé le contrôle
AAA (R83, 2e passe) pour que, de dos à la caméra du jeu, le croissant se lise en C : dessous du bloc de gemme remonté,
bras entre ce bloc et la queue aminci, queue revenue vers le héros et coupée net. L'arc extérieur, le bec et la face du
bloc de gemme sont ceux de la vitrine. Pièces : voussoirs de hauteurs inégales (du simple au double) autour du centre de
l'arc extérieur, bloc de gemme, bandeau, doublure le long du creux, deux grandes arcades. Pixels du recadrage de
forge_weapon_breche (420 × 655, y vers le bas) ; hero_weapons_breche.py les met à l'échelle (hauteur 28..623 = 0,96 m).
"""
import json
import math
import os

import cv2
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
FORGE = os.path.join(HERE, "..", "forge_weapon_breche.py")
OUT = os.path.join(HERE, "rempart_profile.json")
S = 4   # sur-échantillonnage du relevé

# Creux côté héros (pixels) : le nouveau bord intérieur du bloc de gemme à la queue, et le bout de la queue
CARVE = [(372, 270), (322, 293), (271, 323), (228, 361), (199, 407), (183, 458), (183, 515), (188, 548)]
TAIL = [(118, 568), (196, 556), (250, 594), (230, 630), (132, 630), (118, 612)]
GEMBLOCK = [(258, 98), (366, 92), (370, 272), (258, 274)]
ARCHES = [{"angle": 221, "r": 290, "w": 64, "h": 118, "tilt": -12}, {"angle": 203.0, "r": 304, "w": 62, "h": 110, "tilt": -22}]   # place autour du centre de l'arc (°, px), penchées comme sur la vitrine
GEM = {"c": (312, 180), "w": 50, "h": 100}
COURSES = 13          # voussoirs le long de l'arc
LINING_PX = 24       # largeur de la doublure le long du creux
LEDGE_PX = (24, 46)  # le bandeau : juste au-delà de la doublure, sous les arcades
CHIPS = [0.18, 0.47, 0.81]   # arêtes cassées, en fraction de l'arc extérieur


def vitrine_mask():
	"""Masque plein (sans les arcades) de la vitrine, tel que forge_weapon_breche.cutout le détoure."""
	src = open(FORGE, encoding="utf-8").read()
	src = src[:src.rindex("main()")]
	g = {"__file__": os.path.abspath(FORGE), "__name__": "forge"}
	exec(compile(src, FORGE, "exec"), g)
	_, alpha = g["cutout"]()
	m = (alpha > 0.5).astype(np.uint8)
	cs, _ = cv2.findContours(m, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE)
	full = np.zeros_like(m)
	cv2.drawContours(full, [max(cs, key=cv2.contourArea)], -1, 1, -1)
	return full


def fill(pts, shape, scale=1):
	z = np.zeros(shape, np.uint8)
	cv2.fillPoly(z, [np.int32(np.array(pts, float) * scale)], 1)
	return z


def contours(mask, min_px=30, eps=0.8):
	cs, _ = cv2.findContours(mask.astype(np.uint8), cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE)
	out = []
	for c in cs:
		if cv2.contourArea(c) < S * S * min_px:
			continue
		out.append((cv2.approxPolyDP(c, eps * S, True)[:, 0, :] / S).round(2).tolist())
	return out


def arch_poly(c, w, h, tilt, steps=16):
	"""Arcade en plein cintre (pixels), penchée de `tilt` degrés : la même que hero_weapons_breche.arch_poly."""
	r = w / 2
	pts = [(-r, h / 2), (r, h / 2)]
	for k in range(steps + 1):
		a = math.pi * k / steps
		pts.append((r * math.cos(a), -h / 2 + r - r * math.sin(a)))
	ca, sa = math.cos(math.radians(tilt)), math.sin(math.radians(tilt))
	return [(c[0] + x * ca - y * sa, c[1] + x * sa + y * ca) for x, y in pts]


def circle(p1, p2, p3):
	p1, p2, p3 = map(np.array, (p1, p2, p3))
	a = np.array([p2 - p1, p3 - p1]) * 2.0
	b = np.array([p2 @ p2 - p1 @ p1, p3 @ p3 - p1 @ p1])
	return np.linalg.solve(a, b)


def main():
	vit = vitrine_mask()
	shape = vit.shape
	carve = fill(CARVE + [(230, 548), (440, 548), (440, 250)], shape)
	tail = fill(TAIL, shape) & fill([(0, 540), (260, 540), (260, 640), (0, 640)], shape)
	prof = ((vit & (1 - carve)) | tail).astype(np.uint8)
	iou = float((prof & vit).sum() / (prof | vit).sum())
	big = (cv2.GaussianBlur(cv2.resize(prof * 255, None, fx=S, fy=S, interpolation=cv2.INTER_LINEAR), (0, 0), 6) > 127).astype(np.uint8)
	h, w = big.shape
	# Le creux du croissant : ce qui manque à l'enveloppe convexe côté héros (la plus grande poche)
	cs, _ = cv2.findContours(big, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE)
	hull = np.zeros_like(big)
	cv2.fillPoly(hull, [cv2.convexHull(max(cs, key=cv2.contourArea))], 1)
	pockets = (hull & (1 - big)).astype(np.uint8)
	n, lab, st, _ = cv2.connectedComponentsWithStats(pockets)
	hollow = (lab == 1 + int(np.argmax(st[1:, cv2.CC_STAT_AREA]))).astype(np.uint8)
	dist = cv2.distanceTransform(1 - hollow, cv2.DIST_L2, 5) / S
	gemblock = big & fill(GEMBLOCK, (h, w), S)
	below_block = fill([(0, 268), (440, 268), (440, 660), (0, 660)], (h, w), S)
	lining = big & (dist < LINING_PX).astype(np.uint8) & below_block & (1 - gemblock)
	ledge = big & ((dist >= LEDGE_PX[0]) & (dist < LEDGE_PX[1])).astype(np.uint8) & below_block & (1 - gemblock)
	ledge &= fill([(0, 268), (440, 268), (440, 470), (0, 470)], (h, w), S)
	stone = big & (1 - lining) & (1 - gemblock) & (1 - ledge)
	# Voussoirs : secteurs autour du centre de l'arc extérieur, de hauteurs tirées du simple au double
	center = circle((330, 30), (55, 300), (90, 590))
	ang = np.mod(np.arctan2(np.mgrid[0:h, 0:w][0] / S - center[1], np.mgrid[0:h, 0:w][1] / S - center[0]), 2 * np.pi)
	a0 = math.atan2(30 - center[1], 330 - center[0]) % (2 * math.pi)
	a1 = math.atan2(630 - center[1], 120 - center[0]) % (2 * math.pi)
	rng = np.random.default_rng(11)
	weights = rng.uniform(1.0, 2.0, COURSES)
	cuts = np.sort(a0 + (a1 - a0) * np.cumsum(weights)[:-1] / weights.sum())
	# Arcades : deux grandes, en haut à côté du bloc de gemme comme sur la vitrine, le grand axe tourné vers le centre ;
	# aucun joint ne les traverse (un joint qui tomberait dedans glisse au bord le plus proche)
	arches, spans = [], []
	for a in ARCHES:
		mid = math.radians(a["angle"])
		c = (center[0] + a["r"] * math.cos(mid), center[1] + a["r"] * math.sin(mid))
		poly = arch_poly(c, a["w"], a["h"], a["tilt"])
		arches.append({"c": [round(c[0], 1), round(c[1], 1)], "w": a["w"], "h": a["h"], "tilt": a["tilt"]})
		span = [math.atan2(y - center[1], x - center[0]) % (2 * math.pi) for x, y in poly]
		spans.append([min(span) - 0.03, max(span) + 0.03])
		hole = fill(poly, (h, w), S)
		spill = int((hole & (1 - cv2.erode(stone, np.ones((4 * S, 4 * S), np.uint8)))).sum())
		if spill:
			print("attention : l'arcade", a, "sort de la pierre de", spill // (S * S), "px")
	spans.sort()
	merged = [spans[0]]
	for lo, hi in spans[1:]:
		if lo <= merged[-1][1]:
			merged[-1][1] = max(merged[-1][1], hi)
		else:
			merged.append([lo, hi])
	for lo, hi in merged:
		for i, cut in enumerate(cuts):
			if lo < cut < hi:
				cuts[i] = lo if cut - lo < hi - cut else hi
	cuts = np.sort(cuts)
	cuts = np.array([c for i, c in enumerate(cuts) if i == 0 or c - cuts[i - 1] > 0.04])   # deux joints repoussés au même bord : un seul
	pieces = []
	for k in range(len(cuts) + 1):
		lo = -9 if k == 0 else cuts[k - 1]
		hi = 9 if k == len(cuts) else cuts[k]
		for p in contours(stone & ((ang >= lo) & (ang < hi)).astype(np.uint8)):
			pieces.append({"kind": "stone", "poly": p})
	# La doublure déborde un peu sous la pierre voisine (elle est en retrait, le débord reste caché) : pas de fente entre elles
	lining_wide = big & cv2.dilate(lining, np.ones((4 * S, 4 * S), np.uint8)) & (1 - cv2.erode(gemblock, np.ones((4 * S, 4 * S), np.uint8)))
	for kind, mask in (("gemblock", gemblock), ("ledge", ledge), ("lining", lining_wide)):
		for p in contours(mask):
			pieces.append({"kind": kind, "poly": p})
	# Noyau plein derrière les joints : le contour un peu rentré, hors doublure
	core = cv2.erode(big & (1 - lining), np.ones((3 * S, 3 * S), np.uint8))
	outline = contours(big)[0]
	# Arêtes cassées : sur l'arc extérieur (le point le plus loin du centre dans la direction voulue)
	dense, _ = cv2.findContours(big, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE)
	pts = max(dense, key=cv2.contourArea)[:, 0, :] / S
	rad = np.hypot(pts[:, 0] - center[0], pts[:, 1] - center[1])
	pa = np.mod(np.arctan2(pts[:, 1] - center[1], pts[:, 0] - center[0]), 2 * np.pi)
	chips = []
	for t in CHIPS:
		want = a0 + (a1 - a0) * t
		near = np.abs(pa - want) < 0.02
		chips.append(pts[near][np.argmax(rad[near])].round(1).tolist())
	inner_edge = [p for p in contours(lining)[0] if dist[min(int(p[1] * S), h - 1), min(int(p[0] * S), w - 1)] < 4]
	data = {
		"_doc": "Rempart v2 de Brèche : profil de la vue 3 du concept, creusé côté héros (rempart_profile.py ; pixels du recadrage de forge_weapon_breche, y vers le bas)",
		"iou_vitrine": round(iou, 3),
		"vitrine_outline": contours(cv2.resize(vit, None, fx=S, fy=S, interpolation=cv2.INTER_NEAREST))[0],
		"outline": outline,
		"center": center.round(2).tolist(),
		"pieces": pieces,
		"core": contours(core),
		"arches": arches,
		"gem": GEM,
		"chips": chips,
		"inner_edge": inner_edge,
	}
	with open(OUT, "w", encoding="utf-8") as f:
		json.dump(data, f)
	print(OUT, "IoU", round(iou, 3), "pièces", len(pieces), "voussoirs", sum(p["kind"] == "stone" for p in pieces))
	return data, big


if __name__ == "__main__":
	data, big = main()
	if os.environ.get("BS_PROFILE_VIS"):
		vis = cv2.cvtColor(cv2.resize(big * 60, None, fx=1 / S, fy=1 / S), cv2.COLOR_GRAY2BGR)
		col = {"stone": (220, 220, 220), "gemblock": (0, 200, 255), "lining": (255, 120, 0), "ledge": (0, 255, 0)}
		for p in data["pieces"]:
			cv2.polylines(vis, [np.int32(p["poly"])], True, col[p["kind"]], 1)
		for a in data["arches"]:
			cv2.polylines(vis, [np.int32(arch_poly(a["c"], a["w"], a["h"], a["tilt"]))], True, (0, 0, 255), 1)
		for c in data["chips"]:
			cv2.circle(vis, (int(c[0]), int(c[1])), 5, (255, 0, 255), 1)
		cv2.imwrite(os.environ["BS_PROFILE_VIS"], vis)
