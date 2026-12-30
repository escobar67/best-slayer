#!/usr/bin/env python3
"""Retouche en place le GLB Tripo du Fantassin (`assets/models/characters/chr_fantassin_tripo.glb`), sans Blender.

Ce que fait le script (2026-12-06, fil « Adopter le nouveau modèle du Fantassin ») :
  1. Lueur cyan : fabrique une carte d'émission à partir de la couleur de base (fissures et éclats cyan vifs, pleine
     intensité sur les traits fins, 8 % sur les grandes plages) et l'ajoute au matériau (emissiveTexture,
     KHR_materials_emissive_strength). `PaintedLook.stylize` la reconnaît comme « détail lumineux peint ».
  2. Éclats de cape : le matériau passe en double face (la cape n'a qu'une épaisseur : vue de l'intérieur, seules
     quelques faces restaient, d'où des éclats qui semblent flotter). Ensuite, la cape et le tablier étaient peints par
     l'auto-rig sur l'avant-bras, la main, les doigts et les cuisses : leur part de membre passe au tronc
     (voir `fix_cape_weights`).
  3. Textures : couleur de base et normales ramenées de 4096 à 2048 (le héros fait ~250 px de haut à l'écran en jeu).
  4. Cape nettoyée (2026-12-07) : les points cyan isolés du tissu (bruit de génération Tripo) sont retirés de la
     couleur de base avant le calcul de la lueur (`despeckle`, `--speck`) ; lueur adoucie (plages 3 %, intensité 1,6).

  5. Vrai bras gauche et os de cape (2026-12-24) : `cape_fantassin_tripo.py`.

Ne touche pas aux os d'origine (la passe 5 ajoute les siens à la fin) : les clips cuits sur ce squelette restent
valides. Idempotent : la source est toujours le GLB non retouché du commit 3339da2 (copié dans `.scratch/`).

Usage : python3 tools/art/patch_fantassin_tripo_glb.py [--emission-strength 1.6] [--size 2048] [--speck 60]
(demande numpy, Pillow et scipy)
"""
import argparse
import io
import json
import os
import struct
import subprocess

import numpy as np
from PIL import Image, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
GLB = os.path.join(ROOT, "assets/models/characters/chr_fantassin_tripo.glb")
ORIG = os.path.join(ROOT, ".scratch/chr_fantassin_tripo.orig.glb")
ORIG_COMMIT = "3339da2"   # import du GLB Tripo (essai du 2026-12-06), source non retouchée

COMP = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
NCOMP = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def read_glb(path):
    data = open(path, "rb").read()
    jlen = struct.unpack("<I", data[12:16])[0]
    gltf = json.loads(data[20:20 + jlen])
    off = 20 + jlen
    blen = struct.unpack("<I", data[off:off + 4])[0]
    binary = bytearray(data[off + 8:off + 8 + blen])
    return gltf, binary


def write_glb(path, gltf, views):
    """Réécrit le GLB : chaque bufferView reçoit ses octets (liste `views`), alignés sur 4 octets."""
    blob = bytearray()
    for i, raw in enumerate(views):
        while len(blob) % 4:
            blob.append(0)
        gltf["bufferViews"][i]["byteOffset"] = len(blob)
        gltf["bufferViews"][i]["byteLength"] = len(raw)
        blob += raw
    while len(blob) % 4:
        blob.append(0)
    gltf["buffers"] = [{"byteLength": len(blob)}]
    js = json.dumps(gltf, separators=(",", ":")).encode()
    js += b" " * ((4 - len(js) % 4) % 4)
    total = 12 + 8 + len(js) + 8 + len(blob)
    with open(path, "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, total))
        f.write(struct.pack("<II", len(js), 0x4E4F534A))
        f.write(js)
        f.write(struct.pack("<II", len(blob), 0x004E4942))
        f.write(blob)


def view_bytes(gltf, binary, i):
    bv = gltf["bufferViews"][i]
    o = bv.get("byteOffset", 0)
    return bytes(binary[o:o + bv["byteLength"]])


def accessor(gltf, views, idx):
    """Tableau numpy (copie) d'un accesseur, et la fonction qui le réécrit dans sa bufferView."""
    acc = gltf["accessors"][idx]
    bv = gltf["bufferViews"][acc["bufferView"]]
    dtype = np.dtype(COMP[acc["componentType"]])
    n = NCOMP[acc["type"]]
    stride = bv.get("byteStride", dtype.itemsize * n)
    raw = views[acc["bufferView"]]
    start = acc.get("byteOffset", 0)
    rows = np.frombuffer(raw, np.uint8, count=stride * (acc["count"] - 1) + dtype.itemsize * n, offset=start)
    arr = np.lib.stride_tricks.as_strided(rows.view(dtype) if stride % dtype.itemsize == 0 else rows,
                                          shape=(acc["count"], n), strides=(stride, dtype.itemsize)).copy()

    def store(new):
        buf = bytearray(views[acc["bufferView"]])
        new = np.ascontiguousarray(new.astype(dtype))
        for k in range(acc["count"]):
            p = start + k * stride
            buf[p:p + dtype.itemsize * n] = new[k].tobytes()
        views[acc["bufferView"]] = bytes(buf)
    return arr, store


# --- 1. Lueur cyan ---------------------------------------------------------------------------------------------------

def _smooth(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def cyan_mask(im: np.ndarray) -> np.ndarray:
    """Part cyan vif et saturé de chaque texel (0 à 1), `im` en flottants 0..1."""
    r, g, b = im[..., 0], im[..., 1], im[..., 2]
    mx = im.max(-1)
    sat = (mx - im.min(-1)) / (mx + 1e-6)
    return _smooth(0.08, 0.2, b - r) * _smooth(0.05, 0.15, g - r) * _smooth(0.38, 0.6, mx) * _smooth(0.4, 0.6, sat)


def despeckle(base: Image.Image, size: int, max_area: int) -> tuple:
    """Nettoyage de la cape (2026-12-07, « nettoie la cape ») : le tissu Tripo est criblé de points cyan isolés (bruit
    de génération) qui scintillent et salissent la silhouette. Chaque tache cyan de moins de `max_area` texels (à 2048)
    est remplacée par la médiane du tissu autour ; les fissures (traits longs) et les grandes plages restent.
    Renvoie l'image nettoyée et le nombre de taches retirées. Demande scipy (outil de dev, pas le jeu)."""
    from scipy import ndimage
    im = np.asarray(base.convert("RGB").resize((size, size), Image.LANCZOS)).astype(np.float32) / 255.0
    m = cyan_mask(im) > 0.15
    lab, n = ndimage.label(m, structure=np.ones((3, 3)))
    if n == 0:
        return Image.fromarray((im * 255).astype(np.uint8)), 0
    area = ndimage.sum(m, lab, np.arange(1, n + 1))
    limit = max_area * (size / 2048.0) ** 2
    small = np.zeros(n + 1, bool)
    small[1:] = area <= limit
    speck = ndimage.binary_dilation(small[lab], iterations=1)
    k = max(5, int(round(7 * size / 2048)) | 1)
    med = np.stack([ndimage.median_filter(im[..., c], size=k) for c in range(3)], -1)
    # La médiane voit encore la tache : on prend le plus sombre des deux, teinte du tissu sans éclat
    fill = np.minimum(med, ndimage.grey_erosion(im, size=(k, k, 1)) * 0.5 + med * 0.5)
    out = np.where(speck[..., None], fill, im)
    return Image.fromarray(np.clip(out * 255 + 0.5, 0, 255).astype(np.uint8)), int(small.sum())


def emission_map(base: Image.Image, size: int, args_plage: float) -> Image.Image:
    """Carte d'émission : texels cyan vifs et saturés de la couleur de base ; traits fins (fissures) à 100 %,
    grandes plages cyan (tissu clair) à `--plage` (3 %) pour que la cape ne s'allume pas en entier."""
    im = np.asarray(base.convert("RGB").resize((size, size), Image.LANCZOS)).astype(np.float32) / 255.0
    r, g, b = im[..., 0], im[..., 1], im[..., 2]
    e = cyan_mask(im)
    k = int(round(5 * size / 2048)) * 2 + 1   # ouverture morphologique : ce qui survit est une « plage »
    mask = Image.fromarray((e * 255).astype(np.uint8))
    opened = np.asarray(mask.filter(ImageFilter.MinFilter(k)).filter(ImageFilter.MaxFilter(k))).astype(np.float32) / 255
    w = np.clip(np.clip(e - opened, 0, 1) + args_plage * opened, 0, 1)
    col = np.stack([r * 0.6, g, b], -1)
    col = col / np.maximum(col.max(-1, keepdims=True), 1e-3)
    return Image.fromarray((np.clip(col * w[..., None], 0, 1) * 255).astype(np.uint8))


# --- 2. Éclats de cape -----------------------------------------------------------------------------------------------

# Rayon des membres (unités du GLB, hauteur ≈ 1) : au-delà, un sommet peint sur cet os n'en fait pas partie (cape,
# pans du tablier). Mesurés sur les sommets peints à plus de 90 % sur l'os (99e centile + marge) : cuisse 0,076,
# tibia 0,053, bras 0,066, avant-bras 0,036 à 0,059, main 0,024, phalanges 0,007.
LIMB_RADIUS = (("UpLeg", 0.08), ("Leg", 0.06), ("ForeArm", 0.05), ("Arm", 0.07), ("HandThumb", 0.018),
               ("HandIndex", 0.018), ("HandMiddle", 0.018), ("HandRing", 0.018), ("HandPinky", 0.018),
               ("Hand", 0.03))
TORSO = ("Hips", "Spine", "Spine1", "Spine2")
## Avant-bras serré (2026-12-07, retour de Juan David « la cape est collée au bras, elle se déforme au coude ») : le pan
## de cape qui pend le long du bras gauche restait peint sur l'avant-bras et la main (sommets à 4-5 cm de l'axe, sous
## les rayons ci-dessus) : il suivait l'avant-bras et se pliait au coude. Rayon de l'avant-bras ramené près de sa peau,
## fondu court : le pan revient au bassin et au buste. Le bras (au-dessus du coude) garde la cape : sous elle, le
## modèle Tripo n'a pas de bras, elle en tient lieu de manche (sinon l'avant-bras sort, ouvert, du vide).
TIGHT_ARM = (("ForeArm", 0.045),)
TIGHT_FADE = 0.015
## Tissu de cape reconnu à sa couleur (bleu-vert, ou très sombre et pas chaud) : la peau (rosée), le bandage (gris) et
## le cuir (brun) ne le sont pas. Les ourlets de cape qui touchent l'avant-bras et le poignet au repos restaient sous
## le rayon de l'avant-bras ; ceux-là passent au tronc quelle que soit leur distance (côté gauche seulement : le bras
## droit, nu, porte des fissures cyan peintes dans la peau).
CAPE_TEAL = (0.03, 0.01)   # bleu − rouge, vert − rouge
CAPE_SIDE = "Left"
CAPE_DARK = 0.18
## Triangles bras-cape aplatis par `detach_cape_hem` : un sommet au moins à ARM_KEEP sur le bras, un autre au plus à
## ARM_FREE.
ARM_KEEP = 0.5
## Tissu de cape au coude (début de l'avant-bras, `ELBOW_T` de sa longueur) : il va au bras, pas au tronc, pour que la
## manche couvre le coude et que l'avant-bras en sorte au lieu de montrer son bord ouvert.
ELBOW_T = 0.35
ARM_FREE = 0.45
## Cape décollée du bras (2026-12-07, 2e retour de Juan David en jeu : « la cape est toujours collée au coude, elle
## n'est pas séparée ») : le tissu peint sur le bras gauche (au-dessus du coude) n'en garde que `CAPE_ARM_SHARE` ; le
## reste va à la clavicule ou au buste le plus proche. Le bras lui-même reste sous la cape :
## `src/gameplay/player/bras_sous_cape.gd` borne son écart au repos (il n'y a pas de bras modélisé sous le tissu).
CAPE_ARM_SHARE = 0.25


def _forearm_or_hand(name):
    """Avant-bras, main et doigts (pas le bras : la cape y forme la manche, il n'y a pas de bras dessous)."""
    return "ForeArm" in name or "Hand" in name


def _limb_radius(name):
    for key, r in LIMB_RADIUS:
        if name.replace("Left", "").replace("Right", "").startswith(key):
            return r
    return None


def cape_texels(gltf, views, prim, base: Image.Image) -> np.ndarray:
    """Sommets dont le texel de couleur de base est du tissu de cape (`CAPE_TEAL`)."""
    uv, _ = accessor(gltf, views, prim["attributes"]["TEXCOORD_0"])
    im = np.asarray(base.convert("RGB").resize((1024, 1024), Image.LANCZOS)).astype(np.float32) / 255.0
    px = np.clip((uv * 1024).astype(int), 0, 1023)
    c = im[px[:, 1], px[:, 0]]
    teal = (c[:, 2] - c[:, 0] > CAPE_TEAL[0]) & (c[:, 1] - c[:, 0] > CAPE_TEAL[1])
    # Doublure et plis dans l'ombre : très sombres et pas chauds (la peau et le cuir tirent vers le rouge)
    dark = (c.max(1) < CAPE_DARK) & (c[:, 0] - c[:, 2] < 0.02)
    return teal | dark



def fix_cape_weights(gltf, views, prim, args, cloth=None):
    """Report vers le tronc des sommets de la cape et du tablier peints sur les bras, les mains ou les jambes.

    L'auto-rig a peint la cape (qui pend à gauche, près de la main au repos) sur l'avant-bras, la main et les doigts
    gauches, et les pans du tablier sur les cuisses : à chaque geste ils s'arrachaient du reste en pointes et en
    éclats. Pour chaque os d'un membre, un sommet plus loin de l'axe de l'os que le rayon du membre (`LIMB_RADIUS`)
    cède sa part à l'os du tronc le plus proche (hanches, rachis), en fondu sur `--fade` : la peau, le pantalon et
    les bottes ne bougent pas.
    """
    skin = gltf["skins"][0]
    names = [gltf["nodes"][j]["name"].replace("mixamorig:", "") for j in skin["joints"]]
    ibm, _ = accessor(gltf, views, skin["inverseBindMatrices"])
    head = np.array([np.linalg.inv(m.reshape(4, 4).T)[:3, 3] for m in ibm])   # têtes d'os au repos (espace maillage)
    index = {j: i for i, j in enumerate(skin["joints"])}
    tail = {}
    for i, j in enumerate(skin["joints"]):
        kids = [index[c] for c in gltf["nodes"][j].get("children", []) if c in index]
        tail[i] = head[kids].mean(0) if kids else head[i]
    pos, _ = accessor(gltf, views, prim["attributes"]["POSITION"])
    joints, store_j = accessor(gltf, views, prim["attributes"]["JOINTS_0"])
    weights, store_w = accessor(gltf, views, prim["attributes"]["WEIGHTS_0"])
    if weights.dtype != np.float32:
        raise SystemExit("WEIGHTS_0 normalisés entiers : non pris en charge")
    radius = {i: _limb_radius(nm) for i, nm in enumerate(names) if _limb_radius(nm) is not None}
    torso = [names.index(t) for t in TORSO]

    def seg_t(p, i):
        a, b = head[i], tail[i]
        ab = b - a
        return float(np.clip((p - a).dot(ab) / ab.dot(ab), 0.0, 1.0)) if ab.dot(ab) > 1e-12 else 0.0

    def seg_dist(p, i):
        a, b = head[i], tail[i]
        return float(np.linalg.norm(p - (a + (b - a) * seg_t(p, i))))

    tight = {}
    if not args.loose_arms:
        for i, nm in enumerate(names):
            short = nm.replace("Left", "").replace("Right", "")
            for key, r in TIGHT_ARM:
                if short == key:
                    tight[i] = r

    # Os du bras et de la main du côté de la cape (doigts compris)
    tight_side = {i for i in radius if names[i].startswith(CAPE_SIDE) and _forearm_or_hand(names[i])}

    def limit(p, j):
        """Rayon et fondu de l'os `j` pour le sommet `p` : serrés sur le bras (hors épaulière) et l'avant-bras."""
        if j in tight:
            return tight[j], TIGHT_FADE
        return radius[j], args.fade

    upper = names.index(CAPE_SIDE + "Arm")
    holders = torso + [names.index(CAPE_SIDE + "Shoulder")]
    moved = 0
    for v in range(len(pos)):
        p = pos[v]
        gift = 0.0
        sleeve = 0.0
        shoulder = 0.0
        for k in range(4):
            j = int(joints[v, k])
            w = float(weights[v, k])
            if w <= 0.0 or j not in radius:
                continue
            if cloth is not None and cloth[v] and j == upper and not args.loose_arms:
                f = 1.0 - CAPE_ARM_SHARE   # tissu sur le bras gauche : surtout à la clavicule et au buste
                weights[v, k] = w * (1.0 - f)
                shoulder += w * f
                continue
            if cloth is not None and cloth[v] and j in tight_side:
                f = 1.0   # tissu de cape peint sur l'avant-bras gauche : tout au tronc (ou à la manche, au coude)
                if "ForeArm" in names[j] and seg_t(p, j) < ELBOW_T:
                    sleeve += w
            else:
                d = seg_dist(p, j)
                r, fade = limit(p, j)
                if d <= r:
                    continue
                f = min(1.0, (d - r) / fade)
            weights[v, k] = w * (1.0 - f)
            gift += w * f
        if gift <= 0.0 and shoulder <= 0.0:
            continue
        if not args.loose_arms:   # la manche du coude suit le bras comme le reste du tissu du bras
            shoulder += sleeve * (1.0 - CAPE_ARM_SHARE)
            gift -= sleeve * (1.0 - CAPE_ARM_SHARE)
            sleeve *= CAPE_ARM_SHARE
        for target, part in ((min(torso, key=lambda t: seg_dist(p, t)), gift - sleeve), (upper, sleeve),
                             (min(holders, key=lambda t: seg_dist(p, t)), shoulder)):
            if part <= 0.0:
                continue
            slots = [s for s in range(4) if int(joints[v, s]) == target]
            s = slots[0] if slots else int(np.argmin(weights[v]))
            if not slots:
                joints[v, s] = target
                weights[v, s] = 0.0
            weights[v, s] += part
        weights[v] /= max(weights[v].sum(), 1e-6)
        moved += 1
    store_j(joints)
    store_w(weights)
    print(f"cape et tablier : {moved} sommets reportés vers le tronc (fondu {args.fade})")


def detach_cape_hem(gltf, views, prim, base):
    """Ourlet de cape soudé au poignet gauche (2026-12-07) : une fois la cape rendue au tronc, les quelques triangles
    qui relient un sommet du bras (≥ `ARM_KEEP`) à un sommet du tronc (≤ `ARM_FREE`) s'étiraient en longues pointes
    sombres dès que le bras bougeait. Ils sont aplatis (trois fois le même sommet, aire nulle) : l'ourlet se décolle
    du poignet, sans changer ni les sommets ni leur ordre."""
    skin = gltf["skins"][0]
    names = [gltf["nodes"][j]["name"].replace("mixamorig:", "") for j in skin["joints"]]
    side = np.array([n.startswith(CAPE_SIDE) and _forearm_or_hand(n) for n in names])
    joints, _ = accessor(gltf, views, prim["attributes"]["JOINTS_0"])
    weights, _ = accessor(gltf, views, prim["attributes"]["WEIGHTS_0"])
    on_arm = (weights * side[joints]).sum(1)
    idx, store = accessor(gltf, views, prim["indices"])
    tris = idx.reshape(-1, 3)
    w = on_arm[tris]
    cloth = cape_texels(gltf, views, prim, base)
    torn = (w.max(1) >= ARM_KEEP) & (w.min(1) <= ARM_FREE) & cloth[tris].any(1)
    tris[torn] = tris[torn][:, :1]
    store(tris.reshape(idx.shape))
    print(f"ourlet : {int(torn.sum())} triangles bras-cape aplatis")


# --- Assemblage ------------------------------------------------------------------------------------------------------

def jpeg(img: Image.Image, quality=90) -> bytes:
    out = io.BytesIO()
    img.save(out, "JPEG", quality=quality, optimize=True)
    return out.getvalue()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--size", type=int, default=2048, help="côté des textures couleur et normales")
    ap.add_argument("--emission-size", type=int, default=2048)
    ap.add_argument("--emission-strength", type=float, default=1.6)
    ap.add_argument("--plage", type=float, default=0.03, help="éclat des grandes plages cyan (tissu), 0 à 1")
    ap.add_argument("--fade", type=float, default=0.04, help="fondu (unités du GLB) au-delà du rayon d'un membre")
    ap.add_argument("--no-cape", action="store_true")
    ap.add_argument("--no-cape-bones", action="store_true", help="sans bras gauche ni os de cape (avant le 2026-12-24)")
    ap.add_argument("--loose-arms", action="store_true", help="anciens rayons des bras (avant le 2026-12-07)")
    ap.add_argument("--speck", type=int, default=60, help="aire max (texels à 2048) d'un point cyan isolé retiré, 0 = aucun")
    args = ap.parse_args()
    os.makedirs(os.path.dirname(ORIG), exist_ok=True)
    if not os.path.exists(ORIG):
        # Source = le GLB tel qu'importé par le commit d'essai (jamais le GLB déjà retouché : double passage)
        raw = subprocess.run(["git", "show", ORIG_COMMIT + ":assets/models/characters/chr_fantassin_tripo.glb"],
                             cwd=ROOT, capture_output=True, check=True).stdout
        open(ORIG, "wb").write(raw)
    gltf, binary = read_glb(ORIG)
    views = [view_bytes(gltf, binary, i) for i in range(len(gltf["bufferViews"]))]
    mat = gltf["materials"][0]
    prim = gltf["meshes"][0]["primitives"][0]
    pbr = mat["pbrMetallicRoughness"]
    tex_img = lambda t: gltf["textures"][t["index"]]["source"]
    base_i = tex_img(pbr["baseColorTexture"])
    base = Image.open(io.BytesIO(views[gltf["images"][base_i]["bufferView"]]))
    if args.speck > 0:
        base, removed = despeckle(base, args.size, args.speck)
        views[gltf["images"][base_i]["bufferView"]] = jpeg(base, 90)
        print("cape : %d points cyan isolés retirés" % removed)
    # 3. Textures
    for key, t in (("base", pbr["baseColorTexture"]), ("normal", mat["normalTexture"])):
        i = tex_img(t)
        im = Image.open(io.BytesIO(views[gltf["images"][i]["bufferView"]]))
        if im.width > args.size:
            views[gltf["images"][i]["bufferView"]] = jpeg(im.convert("RGB").resize((args.size, args.size), Image.LANCZOS),
                                                          92 if key == "normal" else 90)
    # 1. Émission
    views.append(jpeg(emission_map(base, args.emission_size, args.plage), 92))
    gltf["bufferViews"].append({"buffer": 0, "byteLength": 0})
    gltf["images"].append({"name": "fantasy_warrior_3d_model_emission.jpg", "bufferView": len(views) - 1,
                           "mimeType": "image/jpeg"})
    sampler = gltf["textures"][pbr["baseColorTexture"]["index"]].get("sampler")
    tex = {"source": len(gltf["images"]) - 1}
    if sampler is not None:
        tex["sampler"] = sampler
    gltf["textures"].append(tex)
    mat["emissiveTexture"] = {"index": len(gltf["textures"]) - 1}
    mat["emissiveFactor"] = [1.0, 1.0, 1.0]
    # Cape d'une seule épaisseur : vue de l'intérieur, les faces arrière éliminées ne laissaient que des éclats
    mat["doubleSided"] = True
    mat.setdefault("extensions", {})["KHR_materials_emissive_strength"] = {"emissiveStrength": args.emission_strength}
    used = gltf.setdefault("extensionsUsed", [])
    if "KHR_materials_emissive_strength" not in used:
        used.append("KHR_materials_emissive_strength")
    # 2. Cape
    if not args.no_cape:
        cloth = None if args.loose_arms else cape_texels(gltf, views, prim, base)
        fix_cape_weights(gltf, views, prim, args, cloth)
        if not args.loose_arms:
            detach_cape_hem(gltf, views, prim, base)
        if not args.no_cape_bones:
            import cape_fantassin_tripo   # vrai bras gauche et os de cape (2026-12-24)
            cape_fantassin_tripo.build(gltf, views)
    write_glb(GLB, gltf, views)
    print("écrit", GLB, os.path.getsize(GLB) // 1024, "Ko")


if __name__ == "__main__":
    main()
