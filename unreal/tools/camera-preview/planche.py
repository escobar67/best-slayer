"""Pose l'interface sur les cadres de rendu.py et compose la planche avant / après. PIL. Aperçu, pas une capture du moteur.
Usage : python3 planche.py <dépôt> <cadres.jsonl> <marque.jsonl> <dossier des rendus> <sortie.jpg> <relevés du HUD>
(relevés : BS_MENU_DUMP=<dossier> bash unreal/tools/cloud-tests/run.sh interface)
Marque : BS_MARK_DUMP=marque.jsonl bs-test camera (vraies mâchoires de FBSLockMark)."""
import json, math, sys
from PIL import Image, ImageDraw, ImageFont
REPO, SHOTS, MARKS, DIR, OUT, DUMP = sys.argv[1:7]
sys.path.insert(0, REPO + "/unreal/tools")
from menu_previews import Painter
def hud_of(name):
    """Le vrai dessin du HUD noté par les tests, sur fond transparent."""
    lines = [json.loads(x) for x in open(f"{DUMP}/{name}.jsonl", encoding="utf-8")]
    p = Painter(lines[0]["w"], "")
    p.im = Image.new("RGBA", p.size, (0, 0, 0, 0))
    for one in lines[1:]: getattr(p, one["k"])(one)
    return p.im.resize((1920, 1080), Image.LANCZOS)
HUD = hud_of("hud_boss_1920")
NAMES = {"contremaitre": ("LE CONTREMAÎTRE", "Pilon levé, au large"), "grand_recycleur": ("LE GRAND RECYCLEUR", "Pinces ouvertes, mur à 2 m derrière toi"),
         "astrarique": ("L'ASTRARIQUE", "Cadran levé, mur à 2 m derrière toi"), "mere_crachat": ("MÈRE CRACHAT", "Mortier, mur à 2 m derrière toi")}
bodies = json.load(open(REPO + "/unreal/BestSlayer/Data/presentation.json", encoding="utf-8"))["models"]
marks = [m for m in map(json.loads, open(MARKS)) if m["mark"] == "tenue"]
W, H, CW, CH = 1920, 1080, 960, 540

def frame(row, path):
    im = Image.open(path).convert("RGBA").resize((W, H), Image.LANCZOS)
    layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    layer.alpha_composite(HUD)
    d = ImageDraw.Draw(layer)
    # Le viseur descend quand l'image se relève (UBSHeroViewComponent::AimScreenDrop) : il reste sur le point visé
    aim = H / 2 * (1 + math.tan(math.radians(row["aim_drop"])) / math.tan(math.radians(row["fov"] / 2)))
    for dx, dy in ((-14, 0), (8, 0), (0, -14), (0, 8)):
        d.rectangle([W / 2 + dx - 1, aim + dy - 1, W / 2 + dx + (6 if dy == 0 else 1), aim + dy + (1 if dy == 0 else 6)], fill=(236, 230, 218, 210))
    if row["after"]:
        # Repère de cible, posé où le jeu le pose : au torse du boss
        q, half = math.radians(row["pitch"]), math.tan(math.radians(row["fov"] / 2))
        z = bodies[row["boss"]]["body"]["height"] * 0.75 + 0.2 - row["height"]; x = row["boss_m"] + row["back"]
        depth = x * math.cos(q) + z * math.sin(q)
        cx = W / 2 * (1 - row["shoulder"] / (depth * half * W / H)); cy = H / 2 * (1 - (z * math.cos(q) - x * math.sin(q)) / (depth * half))
        for rim, color in ((True, (8, 12, 18, 215)), (False, (236, 230, 218, 255))):
            for m in marks:
                if bool(m["rim"]) == rim:
                    big = Image.new("L", (640, 640)); ImageDraw.Draw(big).polygon([(320 + 4 * a, 320 + 4 * b) for a, b in m["poly"]], fill=255)
                    mask = big.resize((160, 160), Image.LANCZOS).point(lambda v, a=color[3]: v * a // 255)
                    layer.alpha_composite(Image.merge("RGBA", [Image.new("L", (160, 160), c) for c in color[:3]] + [mask]), (round(cx) - 80, round(cy) - 80))
    return Image.alpha_composite(im, layer).convert("RGB")

rows = [json.loads(x) for x in open(SHOTS)]
pairs = [(i // 2, rows[i], rows[i + 1]) for i in range(0, len(rows), 2)]
F = lambda px, b=False: ImageFont.truetype(f"{REPO}/unreal/BestSlayer/Fonts/SourceSans3-{'SemiBold' if b else 'Body'}.ttf", px)
sheet = Image.new("RGB", (2 * CW + 12, len(pairs) * (CH + 46)), (12, 14, 18))
d = ImageDraw.Draw(sheet)
for k, (i, a, b) in enumerate(pairs):
    y = k * (CH + 46)
    what = NAMES[a["boss"]][1] if (a["boss"], a["wall"]) != ("contremaitre", 3.0) else "Crochet lancé, mur à 3 m derrière toi"
    d.text((14, y + 9), f"Avant   {what}", font=F(24, True), fill=(190, 194, 200)); d.text((CW + 26, y + 9), "Après", font=F(24, True), fill=(236, 230, 218))
    for x, r in ((0, a), (CW + 12, b)):
        t = f"boss visible {r['body'] * 100:.0f} %, armes {r['threat'] * 100:.0f} %"
        d.text((x + CW - 14 - d.textlength(t, F(22)), y + 11), t, font=F(22), fill=(190, 194, 200))
        full = frame(r, f"{DIR}/{i}_{'apres' if r['after'] else 'avant'}.png")
        if k == 0 and r["after"]: full.save(OUT.replace(".jpg", "-plein.jpg"), quality=86)
        sheet.paste(full.resize((CW, CH), Image.LANCZOS), (x, y + 46))
sheet.save(OUT, quality=66, optimize=True)
