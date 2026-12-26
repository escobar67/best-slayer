#!/usr/bin/env python3
"""Aperçus du HUD et des écrans du PvP, sans Unreal.

Redessine ce que les tests cloud ont noté (même code de mise en page que le jeu, vraies polices, vraies images) :
	BS_PVP_DUMP=/tmp/pvp bash unreal/tools/cloud-tests/run.sh pvp
	python3 unreal/tools/pvp_previews.py /tmp/pvp sortie/ [--fond capture.png] [écran…]
Reste propre à Unreal : l'anticrénelage et le crénage de Slate.
"""
import argparse
import json
import pathlib

import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = pathlib.Path(__file__).resolve().parents[2]
UI = ROOT / "assets/ui"
FONTS = ["Cormorant-SemiBold", "SourceSans3-Body", "SourceSans3-SemiBold", "SourceSans3-Bold"]
SS = 2


class Painter:
	def __init__(self, width, backdrop):
		self.w, self.h = round(width * SS), 1080 * SS
		im = Image.new("RGB", (self.w, self.h), (58, 60, 64))
		if backdrop:
			b = Image.open(backdrop).convert("RGB")
			k = max(self.w / b.width, self.h / b.height)
			b = b.resize((round(b.width * k), round(b.height * k)), Image.LANCZOS)
			x, y = (b.width - self.w) // 2, (b.height - self.h) // 2
			im = b.crop((x, y, x + self.w, y + self.h))
		self.a = np.asarray(im, dtype=np.float32) / 255.0
		self.fonts, self.images = {}, {}

	def blend(self, x, y, rgb, alpha):
		"""rgb (h, w, 3) et alpha (h, w) posés en (x, y), rognés à l'écran."""
		h, w = alpha.shape
		x0, y0, x1, y1 = max(x, 0), max(y, 0), min(x + w, self.w), min(y + h, self.h)
		if x1 <= x0 or y1 <= y0:
			return
		s = (slice(y0 - y, y1 - y), slice(x0 - x, x1 - x))
		a = alpha[s][..., None]
		d = self.a[y0:y1, x0:x1]
		d += (rgb[s] - d) * a

	def mesh(self, d):
		p = np.array(d["p"], dtype=np.float32).reshape(-1, 2) * SS
		c = np.array(d["c"], dtype=np.float32)
		for i0, i1, i2 in np.array(d["i"]).reshape(-1, 3):
			a, b, e = p[i0], p[i1], p[i2]
			area = (b[0] - a[0]) * (e[1] - a[1]) - (e[0] - a[0]) * (b[1] - a[1])
			if abs(area) < 1e-6:
				continue
			lo = np.floor(np.minimum(np.minimum(a, b), e)).astype(int)
			hi = np.ceil(np.maximum(np.maximum(a, b), e)).astype(int)
			x0, y0, x1, y1 = max(lo[0], 0), max(lo[1], 0), min(hi[0], self.w), min(hi[1], self.h)
			if x1 <= x0 or y1 <= y0:
				continue
			xs, ys = np.meshgrid(np.arange(x0, x1) + 0.5, np.arange(y0, y1) + 0.5)
			u = ((b[0] - xs) * (e[1] - ys) - (e[0] - xs) * (b[1] - ys)) / area
			v = ((e[0] - xs) * (a[1] - ys) - (a[0] - xs) * (e[1] - ys)) / area
			w = 1 - u - v
			inside = (u >= 0) & (v >= 0) & (w > 0)
			col = u[..., None] * c[i0] + v[..., None] * c[i1] + w[..., None] * c[i2]
			self.blend(x0, y0, col[..., :3], np.where(inside, col[..., 3], 0.0))

	def img(self, d):
		path = UI / d["p"]
		if not path.exists():
			print("image absente :", d["p"])
			return
		im = self.images.setdefault(d["p"], Image.open(path).convert("RGBA"))
		x, y, w, h = d["r"]
		u, v, uw, vh = d["uv"]
		x0, y0 = round(x * SS), round(y * SS)
		pw, ph = max(1, round((x + w) * SS) - x0), max(1, round((y + h) * SS) - y0)
		box = (max(0, u * im.width), max(0, v * im.height), min(im.width, (u + uw) * im.width), min(im.height, (v + vh) * im.height))
		if box[2] - box[0] < 0.01 or box[3] - box[1] < 0.01:
			return
		a = np.asarray(im.resize((pw, ph), Image.LANCZOS, box=box), dtype=np.float32) / 255.0
		self.blend(x0, y0, a[..., :3] * np.clip(np.array(d.get("c", [1, 1, 1, 1])[:3], dtype=np.float32), 0, 1), a[..., 3] * d["a"])

	def text(self, d):
		key = (d["f"], d["px"])
		if key not in self.fonts:
			self.fonts[key] = ImageFont.truetype(str(ROOT / f"unreal/BestSlayer/Fonts/{FONTS[d['f']]}.ttf"), d["px"] * SS)
		f = self.fonts[key]
		gap = d.get("g", 0)
		if gap and len(d["t"]) > 1:
			x = d["x"]
			for ch in d["t"]:
				self.text({**d, "t": ch, "x": x, "g": 0})
				x += f.getlength(ch) / SS + gap
			return
		l, t, r, b = f.getbbox(d["t"], anchor="ls")
		if r <= l or b <= t:
			return
		m = Image.new("L", (r - l + 2, b - t + 2), 0)
		ImageDraw.Draw(m).text((1 - l, 1 - t), d["t"], font=f, fill=255, anchor="ls")
		a = np.asarray(m, dtype=np.float32) / 255.0
		rgb = np.broadcast_to(np.array(d["c"][:3], dtype=np.float32), a.shape + (3,))
		self.blend(round(d["x"] * SS) + l - 1, round(d["y"] * SS) + t - 1, rgb, a * d["c"][3])

	def image(self):
		out = Image.fromarray((np.clip(self.a, 0, 1) * 255 + 0.5).astype(np.uint8))
		return out.resize((self.w // SS, self.h // SS), Image.LANCZOS)


def main():
	ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
	ap.add_argument("dump", type=pathlib.Path)
	ap.add_argument("out", type=pathlib.Path)
	ap.add_argument("screens", nargs="*")
	ap.add_argument("--fond", help="capture de jeu mise derrière")
	args = ap.parse_args()
	args.out.mkdir(parents=True, exist_ok=True)
	for path in sorted(args.dump.glob("*.jsonl")):
		if args.screens and path.stem not in args.screens:
			continue
		lines = [json.loads(l) for l in path.read_text(encoding="utf-8").splitlines()]
		p = Painter(lines[0]["w"], args.fond)
		for d in lines[1:]:
			getattr(p, d["k"])(d)
		p.image().save(args.out / f"{path.stem}.png")
		print(args.out / f"{path.stem}.png")


if __name__ == "__main__":
	main()
