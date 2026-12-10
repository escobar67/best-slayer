"""Planche de direction artistique en une page (audit AAA du 2026-12-09, constat 5).

Assemble les sources d'ambiance (design/art/da-jeu/, moodboard/), une capture de l'arène de référence (La Cour) et
les 4 héros vus depuis la caméra de jeu (captures de tools/qa/capture_direction_heros.gd), avec la palette, les
matières, le rapport réalisme / peinture, les proportions, l'accent de chaque héros et les règles de silhouette.
Le texte reprend design/art/planche-direction.md (qui fait foi) ; les couleurs d'accent sont lues dans les données.

    python3 tools/art/planche_direction.py <dossier des captures> <suffixe des captures> <sortie.jpg>
"""
import json
import sys
import pathlib
from PIL import Image, ImageDraw, ImageFont

ROOT = pathlib.Path(__file__).resolve().parents[2]
W, H = 2400, 1560
BG = (14, 17, 24)
INK = (226, 221, 210)
DIM = (150, 150, 158)
CINZEL = str(ROOT / "assets/ui/fonts/Cinzel-Variable.ttf")
INTER = str(ROOT / "assets/ui/fonts/Inter-Variable.ttf")
HEROES = [("fantassin", "Fantassin Consumé"), ("breche", "Brèche"), ("severe", "Sévère"), ("demain_9", "Demain-9")]

WORLD = [("#1E2633", "nuit ardoise"), ("#3A3F4A", "pierre d'ombre"), ("#8B848A", "pierre pâle"),
         ("#B87333", "cuivre"), ("#6E4A2E", "cuivre patiné"), ("#9AA4AE", "vapeur"), ("#F0BAAD", "ciel rose (lointain)")]
GLOW = [("#2FE0D0", "néon froid"), ("#E05AA8", "néon rose (décor, loin)"), ("#FFB366", "flamme de brasero")]
RESERVED = [("#E0331F", "corps à corps"), ("#6CFF4F", "tirs"), ("#FF8A1F", "feu"), ("#3FA8FF", "foudre"),
            ("#9B4DFF", "Faille"), ("#FFC93C", "récompense")]

RULES = [
    ("Matières", "Pierre, cuivre, laiton, cuir, tissu lourd : rugueux et mats (rugosité ≥ 0,7). Le métal brille par "
     "le liseré, pas par le reflet. Émissif réservé aux fissures d'énergie, gemmes, néons et effets."),
    ("Réalisme / peinture", "70 / 30 : volumes et matières crédibles (modèles Tripo), lumière et couleurs "
     "dirigées comme une illustration. Ni aplats toon ni contour noir ; ombres jamais noires (bleu nuit)."),
    ("Proportions", "Héros 1,8 à 2,1 m, tête un peu forte, épaules, mains et armes exagérées de 10 à 20 % ; "
     "une forme dominante par héros, lisible en ombre chinoise à 64 px."),
    ("Silhouette", "Sur fond sombre, le héros est la chose la plus claire de son voisinage : liseré d'accent "
     "derrière lui, bord plus clair que le fond (contraste mesuré > 0). Sol central mat et sombre, sans couleur réservée."),
    ("Accent par héros", "Une couleur par héros, portée par le liseré et ses effets ; jamais une couleur réservée "
     "saturée. Pâle (saturation ≤ 0,45) quand la teinte voisine une couleur réservée."),
]


def font(path, size, weight=None):
    f = ImageFont.truetype(path, size)
    if weight is not None:
        try:
            f.set_variation_by_axes([weight])
        except OSError:
            pass
    return f


def hexrgb(h):
    h = h.lstrip("#")
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


def cover(img, w, h):
    r = max(w / img.width, h / img.height)
    img = img.resize((round(img.width * r), round(img.height * r)), Image.LANCZOS)
    x, y = (img.width - w) // 2, (img.height - h) // 2
    return img.crop((x, y, x + w, y + h))


def wrap(draw, text, f, width):
    lines, line = [], ""
    for word in text.split():
        trial = (line + " " + word).strip()
        if draw.textlength(trial, font=f) > width and line:
            lines.append(line)
            line = word
        else:
            line = trial
    lines.append(line)
    return lines


def swatches(draw, x, y, title, items, f_title, f_label, size=70, gap=150):
    draw.text((x, y), title, font=f_title, fill=INK)
    y += 40
    for i, (hx, label) in enumerate(items):
        cx = x + i * gap
        draw.rounded_rectangle((cx, y, cx + size, y + size), 10, fill=hexrgb(hx))
        for j, line in enumerate(wrap(draw, label, f_label, gap - 12)[:2]):
            draw.text((cx, y + size + 8 + j * 22), line, font=f_label, fill=DIM)
        draw.text((cx, y + size + 52), hx.upper(), font=f_label, fill=(110, 110, 120))


def hero_crop(img_path):
    """Recadre la capture sur le héros (centre bas de l'image de jeu)."""
    im = Image.open(img_path).convert("RGB")
    w, h = im.size
    box = (int(w * 0.25), int(h * 0.36), int(w * 0.62), int(h * 0.92))
    return im.crop(box)


def main():
    shots, suffix, out = pathlib.Path(sys.argv[1]), sys.argv[2], sys.argv[3]
    sheet = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(sheet)
    f_title = font(CINZEL, 54, 700)
    f_h = font(CINZEL, 30, 600)
    f_t = font(INTER, 21, 400)
    f_s = font(INTER, 18, 400)
    d.text((60, 36), "Best Slayer — direction artistique", font=f_title, fill=INK)
    d.text((62, 104), "Gothique cuivré, vapeur, néons ; rendu détaillé et lueurs fortes, façon splash art. "
           "Dark fantasy · magie · cyberpunk. Le moodboard est une ambiance, pas une liste d'éléments.",
           font=f_t, fill=DIM)
    # Ambiance (sources) et arène de référence
    x, y = 60, 160
    d.text((x, y), "Ambiance", font=f_h, fill=INK)
    srcs = [ROOT / "design/art/da-jeu/da-cite-gothique-neons.jpg", ROOT / "design/art/da-jeu/da-rue-neons-pluie.jpg",
            ROOT / "moodboard/arene-industrielle.png"]
    for i, p in enumerate(srcs):
        sheet.paste(cover(Image.open(p).convert("RGB"), 360, 200), (x + i * 372, y + 46))
    arena = shots / f"breche-trois-quarts-{suffix}.jpg"
    d.text((x + 1130, y), "Arène de référence : la Cour (caméra de jeu)", font=f_h, fill=INK)
    sheet.paste(cover(Image.open(arena).convert("RGB"), 1150, 200), (x + 1130, y + 46))
    # Palettes
    y = 440
    swatches(d, 60, y, "Monde (70 % de l'image, désaturé)", WORLD, f_h, f_s)
    swatches(d, 1150, y, "Lueurs (en bordure)", GLOW, f_h, f_s, gap=140)
    swatches(d, 1600, y, "Réservées", RESERVED, f_h, f_s, gap=125)
    # Héros : capture de jeu + accent lu dans les données
    y = 700
    d.text((60, y), "Les 4 héros, caméra de jeu (trois quarts) — accent de chaque héros", font=f_h, fill=INK)
    for i, (hid, name) in enumerate(HEROES):
        look = json.load(open(ROOT / f"assets/data/heroes/{hid}.json", encoding="utf-8")).get("look", {})
        cx = 60 + i * 580
        crop = hero_crop(shots / f"{hid}-trois-quarts-{suffix}.jpg")
        sheet.paste(cover(crop, 540, 470), (cx, y + 46))
        acc = look.get("accent", "#FFFFFF")
        d.rounded_rectangle((cx, y + 530, cx + 60, y + 570), 8, fill=hexrgb(acc))
        d.text((cx + 76, y + 528), f"{name}", font=f_h, fill=INK)
        d.text((cx + 76, y + 566), f"accent {acc.upper()}", font=f_s, fill=DIM)
    # Règles
    y = 1340
    colw = (W - 120) // len(RULES)
    for i, (title, text) in enumerate(RULES):
        cx = 60 + i * colw
        d.text((cx, y), title, font=f_h, fill=INK)
        for j, line in enumerate(wrap(d, text, f_s, colw - 30)[:7]):
            d.text((cx, y + 44 + j * 24), line, font=f_s, fill=DIM)
    sheet.save(out, quality=88)


if __name__ == "__main__":
    main()
