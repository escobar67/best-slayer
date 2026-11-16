# Génère le picto de Best Slayer depuis le logo validé (assets/ui/astral/title.png, jamais modifié).
# Usage : python3 tools/art/make_icon.py assets/ui/astral/title.png assets/ui/icon/best_slayer_icon.png assets/ui/icon/best_slayer_icon.ico <apercu.png>
import sys
from PIL import Image, ImageDraw, ImageFilter, ImageChops
src = Image.open(sys.argv[1]).convert("RGBA")
# Efface les lettres sauf le « S » central (le logo source n'est pas modifié : copie en mémoire)
import numpy as np
A = np.array(src)
H, W = A.shape[:2]
ys, xs = np.mgrid[0:H, 0:W]
band = (ys >= 117) & (ys <= 266)
keep_s = (xs >= 452) & (xs <= 543)
r, g, b = A[...,0].astype(int), A[...,1].astype(int), A[...,2].astype(int)
star = ((xs-432)**2 + (ys-178)**2 <= 30**2) & (g > r + 50) & (b > r + 50)
erase = band & ~keep_s & ~star
A[...,3] = np.where(erase, 0, A[...,3])
src = Image.fromarray(A)
out_png, out_ico, preview = sys.argv[2], sys.argv[3], sys.argv[4]
S = 1024
# Emblème : anneau + lame en croissant + étoile cyan, centré sur l'anneau du logo
cx, cy, half = 497, 168, 165
crop = Image.new("RGBA", (half*2, half*2), (0,0,0,0))
crop.paste(src.crop((cx-half, cy-half, cx+half, cy+half)), (0,0))
crop = crop.resize((int(S*0.98), int(S*0.98)), Image.LANCZOS)
# Fond : disque sombre bleu nuit avec liseré cyan discret
bg = Image.new("RGBA", (S,S), (0,0,0,0))
d = ImageDraw.Draw(bg)
m = 24
d.ellipse((m,m,S-m,S-m), fill=(14,18,28,255), outline=(70,200,210,255), width=14)
glow = Image.new("RGBA", (S,S), (0,0,0,0))
ImageDraw.Draw(glow).ellipse((S*0.3,S*0.3,S*0.7,S*0.7), fill=(40,150,170,90))
glow = glow.filter(ImageFilter.GaussianBlur(120))
bg = Image.alpha_composite(bg, glow)
# Masque du disque pour l'emblème (les lettres coupées s'estompent au bord)
mask = Image.new("L", (S,S), 0)
ImageDraw.Draw(mask).ellipse((m+40,m+40,S-m-40,S-m-40), fill=255)
mask = mask.filter(ImageFilter.GaussianBlur(40))
layer = Image.new("RGBA", (S,S), (0,0,0,0))
off = (S - crop.width)//2
layer.paste(crop, (off, off))
layer.putalpha(ImageChops.multiply(layer.getchannel("A"), mask))
disc = Image.new("L", (S,S), 0)
ImageDraw.Draw(disc).ellipse((m,m,S-m,S-m), fill=255)
layer.putalpha(ImageChops.multiply(layer.getchannel("A"), disc))
icon = Image.alpha_composite(bg, layer)
icon.resize((256,256), Image.LANCZOS).save(out_png)
icon.save(out_ico, sizes=[(16,16),(32,32),(48,48),(64,64),(128,128),(256,256)])
# Planche d'aperçu aux 4 tailles
sheet = Image.new("RGBA", (256+48+32+16+60, 256), (60,60,60,255))
x = 0
for s in (256,48,32,16):
    sheet.paste(icon.resize((s,s), Image.LANCZOS), (x, 0), icon.resize((s,s), Image.LANCZOS)); x += s+20
sheet.save(preview)
