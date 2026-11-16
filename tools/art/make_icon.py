# Génère le picto « BS » de Best Slayer à partir du logo validé (assets/ui/astral/title.png, jamais modifié) :
# le B de « BEST » et le S central de « SLAYER », isolés du logo, sur un disque bleu nuit à liseré cyan.
# Usage : python3 tools/art/make_icon.py <title.png> <icone.png 256> <icone.ico> <apercu.png>
import sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy import ndimage

src = Image.open(sys.argv[1]).convert("RGBA")
out_png, out_ico, preview = sys.argv[2], sys.argv[3], sys.argv[4]
A = np.array(src)
H, W = A.shape[:2]
ys, xs = np.mgrid[0:H, 0:W]
lum = A[..., 0] * 0.3 + A[..., 1] * 0.59 + A[..., 2] * 0.11


def cut(mask: np.ndarray) -> Image.Image:
    """Copie du logo où seuls les pixels du masque restent visibles, recadrée sur la lettre."""
    B = A.copy()
    B[..., 3] = (B[..., 3] * mask).astype(np.uint8)
    im = Image.fromarray(B)
    return im.crop(im.getbbox())


# B : tout ce qui est à gauche du E, sans la barre de base du mot
mask_b = (((xs <= 150) & (ys < 228)) | ((xs <= 128) & (ys >= 228))) & (ys >= 112) & (ys <= 290)
# S : la pierre claire connexe au centre du S (sans le croissant, le L, la plaque sombre ni le filet cyan),
# élargie de quelques pixels pour garder son contour sombre, avec un bord adouci
box = (xs >= 448) & (xs <= 538) & (ys >= 130) & (ys <= 239)
stone = box & (A[..., 3] > 100) & (lum > 70)
labels, _ = ndimage.label(stone)
s_core = labels == labels[190, 495] if labels[190, 495] else stone
cyan = (A[..., 1].astype(int) > A[..., 0].astype(int) + 40) & (A[..., 2].astype(int) > A[..., 0].astype(int) + 40)
s_mask = ndimage.binary_dilation(s_core, iterations=3) & box & (A[..., 3] > 0) & ~(cyan & (ys > 232))
soft = ndimage.gaussian_filter(s_mask.astype(float), 0.8)
b_img = cut(mask_b.astype(float))
s_img = cut(np.clip(soft * 1.4, 0, 1))

S = 1024
icon = Image.new("RGBA", (S, S), (0, 0, 0, 0))
d = ImageDraw.Draw(icon)
m = 24
d.ellipse((m, m, S - m, S - m), fill=(14, 18, 28, 255), outline=(70, 200, 210, 255), width=14)
glow = Image.new("RGBA", (S, S), (0, 0, 0, 0))
ImageDraw.Draw(glow).ellipse((S * 0.25, S * 0.3, S * 0.75, S * 0.7), fill=(40, 150, 170, 80))
icon = Image.alpha_composite(icon, glow.filter(ImageFilter.GaussianBlur(120)))
# Monogramme : B et S à la même hauteur de lettre, le S légèrement chevauché comme dans le logo
k = 560 / 150.0          # hauteur cible du corps des lettres (≈150 px dans le logo)
bw, bh = int(b_img.width * k), int(b_img.height * k)
sw, sh = int(s_img.width * k), int(s_img.height * k)
b_big = b_img.resize((bw, bh), Image.LANCZOS)
s_big = s_img.resize((sw, sh), Image.LANCZOS)
gap = -int(0.06 * S)
total = bw + gap + sw
x0 = (S - total) // 2 + int(0.02 * S)
top = (S - 560) // 2 - int(0.01 * S)
icon.alpha_composite(b_big, (x0, top - int(4 * k)))
icon.alpha_composite(s_big, (x0 + bw + gap, top + int(2 * k)))
disc = Image.new("L", (S, S), 0)
ImageDraw.Draw(disc).ellipse((m, m, S - m, S - m), fill=255)
icon.putalpha(Image.fromarray(np.minimum(np.array(icon.getchannel("A")), np.array(disc))))
icon.resize((256, 256), Image.LANCZOS).save(out_png)
icon.save(out_ico, sizes=[(16, 16), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)])
sheet = Image.new("RGBA", (256 + 128 + 48 + 32 + 16 + 100, 256), (60, 60, 60, 255))
x = 0
for size in (256, 128, 48, 32, 16):
    small = icon.resize((size, size), Image.LANCZOS)
    sheet.alpha_composite(small, (x, 0))
    x += size + 20
sheet.save(preview)
