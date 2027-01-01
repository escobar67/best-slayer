#!/usr/bin/env python3
"""Planches de l'aperçu des formes : même scène avant et après, caméra du jeu (hero_controller.json > camera), vrais héros, vraies poses.

    scenes.py plan <dossier de travail> <dossier des GLB>        écrit plan.json (prises de plaques.py)
    scenes.py ordres <dossier de travail>                        écrit scene.txt (ordres de preview.cpp)
    scenes.py planches <dossier de travail> <dossier de sortie>  assemble les images
    scenes.py resume <dossier de travail> <fichier.jpg>          une planche pour toutes les formes, recadrée sur le héros
BS_FORME=<id> : une seule transformation. BS_LINES : hauteur des images (540).
"""
import json
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

ICI = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(ICI, "../../.."))
LIGNES = int(os.environ.get("BS_LINES", 540))
TAILLE = (LIGNES * 16 // 9, LIGNES)
JEU = {"de": [-384, 110, 228], "vers": [0, 110, 160], "fov": 102}
# Un allié : il se bat à 7 m, on le voit de trois quarts
ALLIE = {"de": [-560, -520, 250], "vers": [40, -20, 120], "fov": 102}
HEROS = {
    "fantassin": {"clips": [("posture__idle_epaule", 0.6), ("kit__combo_1", 0.2), ("kit__combo_1", 0.3), ("kit__combo_3", 0.3), ("kit__combo_3", 0.43), ("kit__combo_3", 0.53)]},
    "severe": {"clips": [("banque__Spell_Simple_Idle_Loop", 0.4), ("kit__combo_1", 0.1), ("kit__combo_1", 0.2), ("kit__combo_3", 0.2), ("kit__combo_3", 0.33), ("kit__combo_3", 0.43)], "leve": 22},
    "breche": {"clips": [("Idle_Shield_Loop", 0.4), ("kit__combo_1", 0.2), ("kit__combo_1", 0.3), ("kit__combo_3", 0.07), ("kit__combo_3", 0.17), ("kit__combo_3", 0.27)]},
    "demain_9": {"clips": [("Idle_Loop", 0.4), ("kit__combo_1", 0.17), ("kit__combo_1", 0.27), ("kit__combo_3", 0.1), ("kit__combo_3", 0.2), ("kit__combo_3", 0.3)]},
}
FORMES = [("lame_de_l_aube", "fantassin", "#ffffff"), ("reine_des_braises", "severe", "#ffffff"), ("citadelle_vivante", "breche", "#ffffff"),
          ("spectre_de_demain", "demain_9", "#ffffff"), ("arcaniste", "fantassin", "#35e0c8"), ("arcaniste", "breche", "#35e0c8")]
TITRES = {"lame_de_l_aube": "Fantassin, Lame de l'Aube", "reine_des_braises": "Sévère, Reine des Braises", "citadelle_vivante": "Brèche, Citadelle vivante",
          "spectre_de_demain": "Demain-9, Spectre de Demain", "arcaniste": "Arcaniste"}


def lire_json(*path):
    return json.load(open(os.path.join(REPO, *path), encoding="utf-8"))


def choisies():
    only = os.environ.get("BS_FORME")
    return [f for f in FORMES if not only or f[0] == only]


def kit(hero):
    base, over = lire_json("assets/data/heroes", hero + ".json"), os.path.join(REPO, "unreal/BestSlayer/Data/reglages/heroes", hero + ".json")

    def mix(a, b):
        for k, v in b.items():
            if isinstance(v, dict) and isinstance(a.get(k), dict):
                mix(a[k], v)
            else:
                a[k] = v
    if os.path.exists(over):
        mix(base, json.load(open(over, encoding="utf-8")))
    return base


def prise(hero, i, vue):
    return "%s_%d_%s" % (hero, i, vue)


def plan(work, glb):
    prises = []
    weapon = {"bone": "RightHand", "guard_m": [0.084, 0.061, 0.178], "tip_m": [0.736, 0.212, 0.88]}  # presentation.json après la PR 595
    foes = [{"glb": os.path.join(REPO, "assets/models/enemies/enm_faucheur_tripo_rig.glb"), "at": at, "lacet": yaw} for at, yaw in (([330, -40, 0], 180), ([430, 210, 0], 200), ([560, -190, 0], 165))]
    for hero in {h for _, h, _ in choisies()}:
        d, scale = HEROS[hero], kit(hero)["stature"]["scale"]
        for i, (clip, t) in enumerate(d["clips"]):
            for vue, cam in (("jeu", JEU), ("allie", ALLIE)):
                if vue == "allie" and i not in (0, 4):
                    continue
                p = {"nom": prise(hero, i, vue), "glb": os.path.join(glb, hero + ".glb"), "squelette": os.path.join(work, hero + ".txt"), "clip": clip, "t": t,
                     "taille": scale, "leve": d.get("leve", 0), "camera": cam, "ennemis": foes}
                if hero == "fantassin":
                    p["arme"] = weapon
                if hero == "breche":
                    p["pieces"] = [{"glb": os.path.join(glb, "wpn_remparts_breche.glb"), "noeud": n, "at": r[0], "lacet": r[1], "taille": scale} for n, r in zip(("RempartL", "RempartR"), remparts(i))]
                if hero == "severe":
                    p["pieces"] = [{"glb": os.path.join(glb, "wpn_severe_eclats.glb"), "noeud": ("Fragment", "Fragment2")[k % 2], "at": at, "lacet": 40 * k, "taille": 1.25} for k, at in enumerate(((20, -88, 150), (-30, 84, 165), (-60, -30, 190)))]
                prises.append(p)
    json.dump({"taille": TAILLE, "prises": prises}, open(os.path.join(work, "plan.json"), "w"))


def remparts(i):
    """Remparts de Brèche au repos (BSBrecheConst : WallRestSide 0,69, WallRestBack 0,18, WallHeight 1,31, ouverture 0,08 rad), poussés vers l'avant au coup."""
    out = 0 if i in (0, 3) else 190 if i in (1, 4) else 330
    s = 107.5
    return [([-0.18 * s + (out if k == 0 or i > 2 else 0), side * 0.69 * s * (1 if i < 3 else 0.7), 1.31 * s], side * 4.6) for k, side in enumerate((-1, 1))]


def v(*xs):
    return " ".join("%.3f" % x for p in xs for x in (p if isinstance(p, (list, tuple, np.ndarray)) else (p,)))


def porteurs(forme, hero, i, hold):
    """Mêmes repères que UBSBuildFormComponent::Holds."""
    if forme == "lame_de_l_aube":
        g, p = np.array(hold["garde"]), np.array(hold["pointe"])
        return [(g, p - g, (0, 0, 1), np.linalg.norm(p - g) / 105.0, 1)]
    if forme == "reine_des_braises":
        s = np.array(hold["Spine2"])
        return [(s + np.array([-34, 0, 10]), (-0.12, 0, 1), (0, 1, 0), 1, 0)]
    if forme == "citadelle_vivante":
        return [(np.array(at), (0, 0, 1), (math.sin(math.radians(-yaw)), math.cos(math.radians(yaw)), 0), 1.075, 0) for at, yaw in remparts(i)]
    if forme == "spectre_de_demain":
        out = []
        for side in ("Left", "Right"):
            foot, knee, toe = (np.array(hold[side + n]) for n in ("Foot", "Leg", "ToeBase"))
            back = foot - toe
            back = back / max(np.linalg.norm(back), 1)
            shin = (knee - foot) / max(np.linalg.norm(knee - foot), 1)
            way = np.array([0, -1 if side == "Left" else 1, 0])
            out.append((foot + way * 5, way * 0.85 + shin * 0.45 + back * 0.3, shin, 1, 1))
        return out
    s = np.array(hold["Spine2"])
    return [(s + np.array([-22, 20, 16]), (-0.2, 0, 1), (0, 1, 0), 1, 0)]


def tenir(rank, holds):
    return "tenir %d %d %s" % (rank, len(holds), " ".join(v(a, b, c, d) + " %d" % e for a, b, c, d, e in holds))


def ordres(work):
    gestes = lire_json("unreal/BestSlayer/Data/reglages/loot_items.json")["gestes"]
    book = {f["id"]: f for f in lire_json("unreal/BestSlayer/Data/formes_armes.json")["forms"]}
    out = ["taille %d %d" % TAILLE]
    for forme, hero, color in choisies():
        k = kit(hero)
        reach, half = k["attack"]["range"] * 100, k["attack"].get("half_angle_deg", 70)
        tilts, chest = (14, -14, -20), 120 + HEROS[hero].get("leve", 0)
        g = gestes.get(book[forme]["gesture"], {})
        for etat in ("avant", "apres"):
            new = etat == "apres"
            name = lambda n: "%s-%s-%s-%s" % (forme, hero, etat, n)
            hold = lambda i, vue="jeu": json.load(open(os.path.join(work, prise(hero, i, vue) + ".hold")))

            def ouvre(age=2.0):
                out.append("scene " + hero)
                if new:
                    out.append("forme %s %s" % (forme, color))
                    out.append("avance %.3f" % age)

            def image(n, i, vue="jeu", moment=None):
                if new:
                    out.append(tenir(0, porteurs(forme, hero, i, hold(i, vue))))
                cam = JEU if vue == "jeu" else ALLIE
                out.append("image %s %s %s %.1f 1.0" % (name(n), os.path.join(work, prise(hero, i, vue)), v(cam["de"], cam["vers"]), cam["fov"]))

            def coup(fin, r=None):
                r = r or reach
                if hero == "breche":
                    r = min(reach, 330)
                if hero == "severe":
                    r = 260
                out.append("coup %s %.1f %.1f %d %.1f %d %d" % (v((0, 0, chest), (1, 0, 0)), r, 80 if fin else min(half, 70), 1, tilts[2] if fin else tilts[0], int(fin), 2 if fin else 0))

            def geste():
                if not new or not g:
                    return
                shape, dmg = g["shape"], g.get("length", 6)
                fan = g.get("count", 1) if shape == "fan" else 1
                if shape == "burst":
                    out.append("geste %s burst %s %.2f" % (book[forme]["gesture"], v((3.3, -0.4, 0), (3.3, -0.4, 0)), g["radius"]))
                    return
                if shape == "back":
                    out.append("geste %s line %s %.2f" % (book[forme]["gesture"], v((5.6, -0.4, 0.9), (0, 0, 0.9)), g["half_width"]))
                    return
                for f in range(fan):
                    a = math.radians((f - (fan - 1) / 2) * g.get("spread_deg", 0))
                    out.append("geste %s line %s %.2f" % (book[forme]["gesture"], v((0.5, 0, 0.9), (0.5 + dmg * math.cos(a), dmg * math.sin(a), 0.9)), g["half_width"]))

            ouvre()
            image("0-repos", 0)
            ouvre()
            coup(False)
            out.append("avance 0.05")
            image("1-coup", 1)
            out.append("avance 0.067")
            image("2-coup", 2)
            ouvre()
            coup(True)
            geste() if g.get("on") in ("finisher", None) and not g.get("delay") else None
            out.append("avance 0.067")
            image("3-final", 4)
            out.append("avance 0.083")
            image("4-final", 5)
            if g.get("delay") or g.get("on") == "skill":
                geste()
            out.append("avance 0.1")
            image("5-geste", 5)
            out.append("avance 0.08")
            image("6-geste", 5)
            ouvre()
            coup(True)
            out.append("avance 0.067")
            image("7-allie", 4, "allie")
        out.append("scene " + hero)
        out.append("forme %s %s" % (forme, color))
        for n, t in enumerate((0.1, 0.17, 0.2, 0.25)):
            if n == 0:
                holds = porteurs(forme, hero, 0, hold(0))
                out.append("forge " + v(holds[0][0], holds[0][1] / np.linalg.norm(holds[0][1])))
            out.append("avance %.3f" % t)
            out.append(tenir(0, porteurs(forme, hero, 0, hold(0))))
            out.append("image %s-%s-forge-%d %s %s %.1f 1.0" % (forme, hero, n, os.path.join(work, prise(hero, 0, "jeu")), v(JEU["de"], JEU["vers"]), JEU["fov"]))
    open(os.path.join(work, "scene.txt"), "w").write("\n".join(out) + "\n")


def blur(a, r):
    for axis in (0, 1, 0, 1):
        pad = [(0, 0)] * 3
        pad[axis] = (r + 1, r)
        c = np.cumsum(np.pad(a, pad, mode="edge"), axis=axis)
        n = a.shape[axis]
        a = (np.take(c, np.arange(2 * r + 1, n + 2 * r + 1), axis=axis) - np.take(c, np.arange(0, n), axis=axis)) / (2 * r + 1)
    return a


def ton(path):
    """Bloom et courbe de tons approchés, comme vfx-preview/sheet.py."""
    x = np.fromfile(path, np.float32).reshape(TAILLE[1], TAILLE[0], 3) * 1.15
    glow = np.clip(x - 1.0, 0, 6)
    for radius, k in ((4, 0.25), (14, 0.14), (36, 0.06)):
        x = x + k * blur(glow, max(radius * LIGNES // 540, 1))
    y = np.clip((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0, 1)
    return Image.fromarray((np.power(y, 1 / 2.2) * 255).astype(np.uint8))


def planches(work, dest):
    os.makedirs(dest, exist_ok=True)
    font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 17)
    w, h = 640, 360
    for forme, hero, _ in choisies():
        rows = [("AVANT", ["avant-" + n for n in ("0-repos", "1-coup", "4-final", "6-geste")]), ("APRÈS", ["apres-" + n for n in ("0-repos", "1-coup", "4-final", "6-geste")]),
                ("APRÈS, l'arme se forge", ["forge-%d" % n for n in range(4)]), ("AVANT puis APRÈS, chez un allié", ["avant-7-allie", "apres-7-allie", "apres-2-coup", "apres-4-final"])]
        sheet = Image.new("RGB", (w * 4, (h + 26) * len(rows)), (18, 18, 22))
        draw = ImageDraw.Draw(sheet)
        for r, (title, names) in enumerate(rows):
            draw.text((8, r * (h + 26) + 3), "%s — %s" % (TITRES[forme], title), fill=(235, 235, 235), font=font)
            for c, n in enumerate(names):
                src = os.path.join(work, "raw", "%s-%s-%s.raw" % (forme, hero, n))
                img = ton(src)
                img.save(os.path.join(dest, "%s-%s-%s.png" % (forme, hero, n)))
                sheet.paste(img.resize((w, h), Image.LANCZOS), (c * w, r * (h + 26) + 26))
        for n in ("2-coup", "3-final", "5-geste"):
            ton(os.path.join(work, "raw", "%s-%s-apres-%s.raw" % (forme, hero, n))).save(os.path.join(dest, "%s-%s-apres-%s.png" % (forme, hero, n)))
        path = os.path.join(dest, "planche-%s-%s.jpg" % (forme, hero))
        sheet.save(path, quality=88)
        print(path)


def resume(work, path):
    colonnes = [("Avant, au repos", "avant-0-repos"), ("Au repos", "apres-0-repos"), ("Avant, 3e coup", "avant-4-final"), ("3e coup", "apres-4-final"), ("Geste", "apres-6-geste")]
    font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 15)
    w, h, top = 400, 250, 24
    rows = [f for f in FORMES if f[:2] != ("arcaniste", "breche")]
    sheet = Image.new("RGB", (w * len(colonnes), (h + top) * len(rows)), (18, 18, 22))
    draw = ImageDraw.Draw(sheet)
    for r, (forme, hero, _) in enumerate(rows):
        for c, (title, n) in enumerate(colonnes):
            img = ton(os.path.join(work, "raw", "%s-%s-%s.raw" % (forme, hero, n)))
            x, y, z = int(TAILLE[0] * 0.13), int(TAILLE[1] * 0.14), int(TAILLE[0] * 0.58)
            sheet.paste(img.crop((x, y, x + z, y + z * h // w)).resize((w, h), Image.LANCZOS), (c * w, r * (h + top) + top))
            draw.text((c * w + 6, r * (h + top) + 3), (TITRES[forme] + " : " + title.lower()) if c == 1 else title, fill=(235, 235, 235), font=font)
    sheet.save(path, quality=84)
    print(path)


{"plan": plan, "ordres": ordres, "planches": planches, "resume": resume}[sys.argv[1]](*sys.argv[2:])
