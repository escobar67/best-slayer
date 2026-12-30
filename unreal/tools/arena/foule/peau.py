"""La matière que le jeu donne à chaque corps, cuite sur son atlas pour l'aperçu de foule : réglages du modèle (saturation, teinte, clarté,
rouge franc, rugosité, métal, usure) puis matière de près, calculés par matieres/calcul.py, donc par le shader du jeu. Le rang de lumière
vient après, dans foule.py.

  baked("tireur", chemin_du_glb)  →  {"nom": matériau du corps, "pres": (couleur, finition), "loin": (…), "loin_cm": …, "specular": …}
Cuit une fois par réglage, dans le dossier temporaire. Sans matière de près, seules les cartes « loin » existent.
"""
import hashlib
import json
import os
import sys
import tempfile

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
MATTER = os.path.normpath(os.path.join(HERE, "..", "..", "matieres"))
for _p in (MATTER, os.path.dirname(MATTER)):
    if _p not in sys.path:
        sys.path.insert(0, _p)
import calcul             # noqa: E402
import cuire_masques      # noqa: E402
import glb_np             # noqa: E402
import matiere_regles     # noqa: E402
import regards            # noqa: E402

SIZE = 1024
RED, DULL = (.8, .02, .014), (.34, .2, .11)     # setup_materials.py > ROUGE_FRANC : rouge gardé, ou éteint en brun
CODE = [os.path.join(MATTER, n) for n in ("matiere.hlsl", "calcul.py", "regards.py", "bruit.png")] + [
    os.path.join(os.path.dirname(MATTER), n) for n in ("matiere_regles.py", "material_look.py")] + [os.path.abspath(__file__)]


def digest(paths):
    """Empreinte du contenu de fichiers ; un absent compte comme absent."""
    h = hashlib.sha256()
    for path in paths:
        h.update(os.path.basename(path).encode())
        if os.path.exists(path):
            with open(path, "rb") as f:
                h.update(hashlib.sha256(f.read()).digest())
    return h.hexdigest()[:16]


def _known(model_id):
    return any(m["id"] == model_id for m in json.load(open(os.path.join(os.path.dirname(MATTER), "models.json"), encoding="utf-8"))["models"])


def look(model_id, name, path):
    """Réglages du jeu pour un matériau du modèle, rouge franc compris."""
    s = regards.setup()
    out = regards.look(model_id, name, path)
    out["rouge_franc"] = float(s["look_for"](model_id, regards.model(model_id).get("look")).get("red_keep", 0.0))
    return out


def _sources(model_id, path):
    """Tout ce qui décide de la matière d'un corps, hors réglages lus par look()."""
    own = matiere_regles.charger()["modeles"].get(model_id, {})
    files = [path, matiere_regles.masque(model_id)] + CODE
    files += [matiere_regles.planche(s["planche"]) for s in own.get("emplacements", {}).values()]
    return files + ([matiere_regles.pieces(model_id)] if own.get("pieces") else [])


def _red(maps, path, own):
    """ROUGE_FRANC : un tissu rouge garde sa couleur quand la désaturation grise le reste."""
    gltf, binary = glb_np.load(path)
    ref = glb_np.body(gltf, binary)["materiau"]["pbrMetallicRoughness"]["baseColorTexture"]
    raw = np.asarray(glb_np.image(gltf, binary, path, ref).resize((SIZE, SIZE), Image.BOX), dtype=np.float64) / 255
    raw = calcul.to_linear(raw)[maps["dedans"]]
    red = np.clip((raw[:, 0] / (raw[:, 1:].max(1) + .002) - 1.35) * 1.6, 0, 1)[:, None] * abs(own["rouge_franc"])
    pure = raw[:, :1] * np.array(DULL if own["rouge_franc"] < 0 else RED) * np.array(own["teinte"]) * (1 - .5 * own["Grime"])
    maps["base"] = maps["base"] * (1 - red) + pure * red


def _spread(picture, inside, steps=6):
    """Déborde les îlots de l'atlas : une lecture au bord ne ramène pas le fond."""
    known = inside.copy()
    for _ in range(steps):
        for axis, way in ((0, 1), (0, -1), (1, 1), (1, -1)):
            near, there = np.roll(picture, way, axis), np.roll(known, way, axis)
            take = there & ~known
            picture[take] = near[take]
            known |= take
    return picture


def _write(folder, tag, inside, color, rough, metal):
    """Couleur en sRGB, plafonnée à 1 ; finition : vert rugosité, bleu métal, comme une carte glTF."""
    c = np.clip(color, 0, 1)
    c = np.where(c <= .0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - .055)
    out = []
    for name, rows in (("couleur", c), ("finition", np.stack([rough * 0, rough, metal], 1))):
        picture = np.zeros((SIZE, SIZE, 3))
        picture[inside] = np.clip(rows, 0, 1)
        path = os.path.join(folder, "{}_{}.png".format(tag, name))
        Image.fromarray((_spread(picture, inside) * 255 + .5).astype(np.uint8)).save(path)
        out.append(path)
    return out


def baked(model_id, path):
    if not _known(model_id):
        raise SystemExit("peau.py : {} absent de models.json".format(model_id))
    gltf, binary = glb_np.load(path)
    body = glb_np.body(gltf, binary)["materiau"]
    own = look(model_id, body.get("name", ""), path)
    near = matiere_regles.parametres(model_id, materiau=body.get("name", ""))
    key = hashlib.sha256(json.dumps([own, near, digest(_sources(model_id, path))], sort_keys=True).encode()).hexdigest()[:16]
    folder = os.path.join(tempfile.gettempdir(), "bs-peaux", "{}_{}".format(model_id, key))
    book = os.path.join(folder, "peau.json")
    if not os.path.exists(book):
        os.makedirs(folder, exist_ok=True)
        maps = calcul.game_maps(model_id, path, SIZE)
        if own["rouge_franc"]:
            _red(maps, path, own)
        inside, out = maps["dedans"], {"nom": body.get("name", ""), "specular": own["Specular"], "glow": own["glow"], "pres": None}
        if near:
            for tag, vu in (("pres", 1.0), ("loin", 0.0)):
                r = calcul.corps(model_id, path, maps=dict(maps), vu=vu)
                out[tag] = _write(folder, tag, inside, r["couleur"], r["rug"], r["met"])
            out["loin_cm"] = matiere_regles.LOIN[near["niveau"]]
        else:
            out["loin"] = _write(folder, "loin", inside, maps["base"], maps["rugosite"], maps["metal"])
        json.dump(out, open(book, "w", encoding="utf-8"))
    return json.load(open(book, encoding="utf-8"))


if __name__ == "__main__":
    for kind, glb in zip(sys.argv[1::2], sys.argv[2::2]):
        print(kind, baked(kind, glb))
