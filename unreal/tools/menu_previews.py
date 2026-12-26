#!/usr/bin/env python3
"""Aperçus des menus Unreal, sans Unreal.

Rejoue les commandes de dessin notées par les tests cloud (même code de mise en page que le jeu, vraies polices, vraies images) :
	BS_MENU_DUMP=/tmp/menus bash unreal/tools/cloud-tests/run.sh menus
	python3 unreal/tools/menu_previews.py /tmp/menus sortie/ [--fond partie=capture.png] [ecran…]
Reste propre à Unreal : l'anticrénelage et le crénage de Slate, et le flou du fond.
"""
import argparse
import json
import pathlib

from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = pathlib.Path(__file__).resolve().parents[2]
UI = ROOT / "assets/ui"
FONTS = ["Cormorant-SemiBold", "SourceSans3-Body", "SourceSans3-SemiBold", "SourceSans3-Bold"]
SS = 2  # suréchantillonnage : bords et filets fins
OVER_GAME = ("pause", "victoire", "defaite", "hub", "options", "forge", "reconnexion", "hud_", "avis")


def font_path(name):
	for ext in ("ttf", "otf"):
		for p in (ROOT / "unreal/BestSlayer/Fonts").glob(f"{name}.{ext}"):
			return str(p)
	raise SystemExit(f"police absente : {name}")


class Painter:
	def __init__(self, width, backdrop):
		self.size = (round(width * SS), 1080 * SS)
		self.im = Image.new("RGBA", self.size, (12, 14, 17, 255))
		if backdrop:
			b = Image.open(backdrop).convert("RGBA")
			k = max(self.size[0] / b.width, self.size[1] / b.height)
			b = b.resize((round(b.width * k), round(b.height * k)), Image.LANCZOS)
			x, y = (b.width - self.size[0]) // 2, (b.height - self.size[1]) // 2
			self.im.paste(b.crop((x, y, x + self.size[0], y + self.size[1])))
		self.fonts = {}
		self.images = {}

	@staticmethod
	def rgba(c):
		return tuple(max(0, min(255, round(v * 255))) for v in c)

	def over(self, layer, x, y):
		self.im.alpha_composite(layer.crop((max(0, -x), max(0, -y), layer.width, layer.height)), (max(0, x), max(0, y))) if x < self.im.width and y < self.im.height and x + layer.width > 0 and y + layer.height > 0 else None

	def px(self, r):
		x0, y0 = round(r[0] * SS), round(r[1] * SS)
		return x0, y0, max(1, round((r[0] + r[2]) * SS) - x0), max(1, round((r[1] + r[3]) * SS) - y0)

	def box(self, d):
		x, y, w, h = self.px(d["r"])
		self.over(Image.new("RGBA", (w, h), self.rgba(d["c"])), x, y)

	def grad(self, d):
		x, y, w, h = self.px(d["r"])
		n = w if d["x"] else h
		strip = Image.new("RGBA", (n, 1))
		stops = d["s"]
		for i in range(n):
			t = (i + 0.5) / n
			a, b = stops[0], stops[-1]
			for p, q in zip(stops, stops[1:]):
				if p[0] <= t <= q[0]:
					a, b = p, q
			u = 0 if b[0] <= a[0] else min(1, max(0, (t - a[0]) / (b[0] - a[0])))
			strip.putpixel((i, 0), self.rgba([m + (k - m) * u for m, k in zip(a[1], b[1])]))
		self.over(strip.resize((w, h)) if d["x"] else strip.rotate(-90, expand=True).resize((w, h)), x, y)

	def img(self, d):
		path = UI / d["p"]
		if not path.exists():
			return
		u, v, uw, vh = d["uv"]
		small = path.parent / "petit" / path.name
		if d["r"][2] / uw <= 112 and small.exists(): # comme UBSMenuTextures::Drawn
			path = small
		if path not in self.images:
			self.images[path] = Image.open(path).convert("RGBA")
		im = self.images[path]
		x, y, w, h = self.px(d["r"])
		im = im.resize((w, h), Image.LANCZOS, box=(u * im.width, v * im.height, min(im.width, (u + uw) * im.width), min(im.height, (v + vh) * im.height)))
		t = d["c"]
		if t != [1, 1, 1, 1]:
			im = Image.merge("RGBA", [ch.point(lambda p, k=min(k, 1): round(p * k)) # comme Linear de BSMenuSlateCanvas : une teinte s'arrête à 1
				 for ch, k in zip(im.split(), t)])
		self.over(im, x, y)

	def font(self, f, px):
		key = (f, round(px * SS * 4))
		if key not in self.fonts:
			self.fonts[key] = ImageFont.truetype(font_path(FONTS[f]), px * SS)
		return self.fonts[key]

	def text(self, d):
		d = dict(d, t=d["t"].replace("'", "\u2019")) # comme FBSMenuSlateCanvas
		f = self.font(d["f"], d["px"] * d["sc"])
		gap = d["tr"] * d["px"] * d["sc"] * SS / 1000
		width = sum(f.getlength(c) + gap for c in d["t"]) if gap else f.getlength(d["t"])
		x = d["x"] * SS - (width / 2 if d["a"] == 1 else width if d["a"] == 2 else 0)
		y = d["y"] * SS
		h = int(d["px"] * d["sc"] * SS)
		pad = h
		layer = Image.new("RGBA", (int(width) + 2 * pad, 3 * h), (0, 0, 0, 0))
		dr = ImageDraw.Draw(layer)

		def write(dx, dy, color):
			cx = pad + dx
			if not gap:
				dr.text((cx + x % 1, 2 * h + dy), d["t"], font=f, fill=color, anchor="ls")
				return
			for c in d["t"]:
				dr.text((cx + x % 1, 2 * h + dy), c, font=f, fill=color, anchor="ls")
				cx += f.getlength(c) + gap

		if d["sh"] > 0:
			write(SS, 2 * SS, (0, 0, 0, round(255 * d["sh"] * d["c"][3])))
		self.over(layer, int(x) - pad, int(y) - 2 * h)
		layer = Image.new("RGBA", layer.size, self.rgba(d["c"])[:3] + (0,))
		dr = ImageDraw.Draw(layer)
		write(0, 0, self.rgba(d["c"]))
		self.over(layer, int(x) - pad, int(y) - 2 * h)

	def shape(self, d, draw):
		"""Forme libre dessinée quatre fois plus grand puis réduite : bords lissés comme dans le jeu."""
		m = d.get("w", 0) + 2
		xs, ys = [p[0] for p in d["p"]], [p[1] for p in d["p"]]
		x0, y0 = int((min(xs) - m) * SS), int((min(ys) - m) * SS)
		w, h = int((max(xs) + m) * SS) - x0 + 1, int((max(ys) + m) * SS) - y0 + 1
		mask = Image.new("L", (w * 4, h * 4), 0)
		draw(ImageDraw.Draw(mask), [((x * SS - x0) * 4, (y * SS - y0) * 4) for x, y in d["p"]])
		c = self.rgba(d["c"])
		layer = Image.new("RGBA", (w, h), c[:3] + (0,))
		layer.putalpha(mask.resize((w, h), Image.LANCZOS).point(lambda v: v * c[3] // 255))
		self.over(layer, x0, y0)

	def poly(self, d):
		self.shape(d, lambda dr, p: dr.polygon(p, fill=255))

	def stroke(self, d):
		self.shape(d, lambda dr, p: dr.line(p, fill=255, width=max(1, round(d["w"] * SS * 4)), joint="curve"))

	def glow(self, d):
		s = d["d"] * SS
		x, y, w, h = self.px(d["r"])
		m = int(s * 2)
		mask = Image.new("L", (w + 2 * m, h + 2 * m), 0)
		ImageDraw.Draw(mask).rectangle((m, m, m + w, m + h), fill=self.rgba(d["c"])[3])
		mask = mask.filter(ImageFilter.GaussianBlur(s * 0.6))
		layer = Image.new("RGBA", mask.size, self.rgba(d["c"])[:3] + (0,))
		layer.putalpha(mask)
		self.over(layer, x - m, y - m)


def main():
	ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
	ap.add_argument("dump", type=pathlib.Path)
	ap.add_argument("out", type=pathlib.Path)
	ap.add_argument("names", nargs="*")
	ap.add_argument("--fond", default="", help="capture du jeu derrière les menus de partie")
	ap.add_argument("--echelle", type=int, default=1, choices=(1, 2))
	a = ap.parse_args()
	a.out.mkdir(parents=True, exist_ok=True)
	for f in sorted(a.dump.glob("*.jsonl")):
		if a.names and f.stem not in a.names:
			continue
		lines = [json.loads(l) for l in f.read_text(encoding="utf-8").splitlines()]
		p = Painter(lines[0]["w"], a.fond if a.fond and f.stem.startswith(OVER_GAME) else "")
		for d in lines[1:]:
			getattr(p, d["k"])(d)
		im = p.im.convert("RGB")
		if a.echelle != SS:
			im = im.resize((im.width * a.echelle // SS, im.height * a.echelle // SS), Image.LANCZOS)
		im.save(a.out / f"{f.stem}.png")
		print(a.out / f"{f.stem}.png")


if __name__ == "__main__":
	main()
