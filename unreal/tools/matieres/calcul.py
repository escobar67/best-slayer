"""La matière de près calculée sur le corps entier, sans Unreal : matiere.hlsl compilé tel quel en C++ (g++), jamais recopié.

  from calcul import corps ; r = corps("tank", chemin_du_glb)   →  par pixel d'atlas : couleur, rugosité, métal avant et après, emplacement, part de nu
Sert à accorder.py (finition obtenue APRÈS l'usure, la crasse et la poudre) et à check_matieres.py. Besoins : numpy, pillow, g++.
"""
import ctypes
import json
import os
import re
import subprocess
import tempfile

import numpy as np
from PIL import Image

import cuire_masques
import glb_np
import material_look
import matiere_regles
import regards

HERE = os.path.dirname(os.path.abspath(__file__))
LUM = np.array([0.2126, 0.7152, 0.0722])
VECTORS = ("Plan", "Accord", "Rug", "Use", "Nu", "NuPbr")
_LIB = []

CPP = r"""
#include <cmath>
#include <algorithm>
struct float3 { float x, y, z; float3() : x(0), y(0), z(0) {} float3(float a, float b, float c) : x(a), y(b), z(c) {} };
#define OP(o) static float3 operator o(float3 a, float3 b) { return float3(a.x o b.x, a.y o b.y, a.z o b.z); } \
	static float3 operator o(float3 a, float b) { return float3(a.x o b, a.y o b, a.z o b); } static float3 operator o(float a, float3 b) { return float3(a o b.x, a o b.y, a o b.z); }
OP(+) OP(-) OP(*) OP(/)
static float min(float a, float b) { return a < b ? a : b; }
static float max(float a, float b) { return a > b ? a : b; }
static float dot(float3 a, float3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static float abs(float a) { return std::fabs(a); }
static float lerp(float a, float b, float t) { return a + (b - a) * t; }
static float3 lerp(float3 a, float3 b, float t) { return a + (b - a) * t; }
static float step(float a, float x) { return x >= a ? 1.0f : 0.0f; }
static float smoothstep(float a, float b, float x) { float t = min(max((x - a) / (b - a), 0.0f), 1.0f); return t * t * (3 - 2 * t); }
FONCTIONS
#define V(p, i) float3((p)[3 * (i)], (p)[3 * (i) + 1], (p)[3 * (i) + 2])
#define P(k) V(par, k)
#define CHOIX(k) BsChoix(z, P(k), P((k) + 6), P((k) + 12))
extern "C" void bruit_uv(int n, const float* q, const float* par, float* uv) { for (int i = 0; i < n; ++i) { float3 r = BsBruitUV(V(q, i), P(22).x); uv[2 * i] = r.x; uv[2 * i + 1] = r.y; } }
extern "C" void plans(int n, int simple, const float* q, const float* nr, const float* zone, const float* bruit, const float* par, float* uv)
{
	for (int i = 0; i < n; ++i)
	{
		float3 z = BsUn(V(zone, i)), a, b; float w;
		float carreau = CHOIX(0).x;
		BsPlans(V(q, i), V(nr, i), bruit[i], carreau, a, b, w);
		if (simple) { a = b = BsPlan(V(q, i), V(nr, i), bruit[i], carreau); w = 1; }
		float r[5] = {a.x, a.y, b.x, b.y, w};
		std::copy(r, r + 5, uv + 5 * i);
	}
}
extern "C" void matiere(int n, const float* base, const float* rug, const float* metal, const float* zone, const float* courbe, const float* nr, const float* bruit,
	const float* ton, const float* piece, const float* par, float vu, float* out)
{
	for (int i = 0; i < n; ++i)
	{
		float3 z = BsUn(V(zone, i));
		float force = BsForce(V(zone, i));
		float nu, crasse, filet, poudre, r, m;
		float t = lerp(0.5f, ton[i], force);
		BsUsure(force, courbe[i], t, bruit[i], piece[2 * i + 1], BsDessus(V(nr, i), bruit[i]), CHOIX(3), P(20).y, dot(z, P(21)), vu, nu, crasse, filet, poudre);
		float3 c = BsCouleur(V(base, i), force, t, bruit[i], piece[2 * i], vu, nu, crasse, filet, poudre, CHOIX(1), CHOIX(0).z, P(22).y, BsDessous(CHOIX(4), P(23), P(20).x, piece[2 * i + 1]), P(18), P(19), P(23));
		float3 k = CHOIX(5);
		BsRugMetal(rug[i], metal[i], force, t, nu, crasse, filet, poudre, CHOIX(2), k.z, k, P(20).z, r, m);
		float o[9] = {c.x, c.y, c.z, r, m, nu, crasse, filet, poudre};
		std::copy(o, o + 9, out + 9 * i);
	}
}
"""


def library():
    if not _LIB:
        with open(os.path.join(HERE, "matiere.hlsl"), encoding="utf-8") as f:
            source = re.sub(r"\bout (float3?) ", r"\1& ", f.read())
        source = re.sub(r"(?<![\w.])(\d+\.\d+)(?![\w.])", r"\1f", source)
        folder = tempfile.mkdtemp(prefix="bs-calcul-")
        path = os.path.join(folder, "matiere.cpp")
        with open(path, "w", encoding="utf-8") as f:
            f.write(CPP.replace("FONCTIONS", source))
        subprocess.run(["g++", "-O2", "-shared", "-fPIC", "-w", "-o", path[:-3] + "so", path], check=True)
        _LIB.append(ctypes.CDLL(path[:-3] + "so"))
    return _LIB[0]


def _p(a):
    return a.ctypes.data_as(ctypes.c_void_p)


def _f(a):
    return np.ascontiguousarray(a, dtype=np.float32)


def read(image, uv):
    """Lecture bilinéaire qui se répète, v vers le bas : comme l'échantillonneur d'Unreal au premier niveau."""
    h, w = image.shape[:2]
    x, y = uv[:, 0] * w - 0.5, uv[:, 1] * h - 0.5
    i, j = np.floor(x).astype(int), np.floor(y).astype(int)
    a, b = (x - i)[:, None], (y - j)[:, None]
    at = lambda di, dj: image[(j + dj) % h, (i + di) % w]
    return (at(0, 0) * (1 - a) + at(1, 0) * a) * (1 - b) + (at(0, 1) * (1 - a) + at(1, 1) * a) * b


def to_linear(c):
    return np.where(c >= 0.04045, ((c + 0.055) / 1.055) ** 2.4, c / 12.92)


def vectors(near):
    """Paramètres du maître dans l'ordre attendu par le C++."""
    v = near["vectors"]
    empty = {"Plan": (100, 0, 0), "Accord": (1, 1, 1), "Rug": (1, 0, 0), "NuPbr": (0.5, 0, 0)}
    rows = [v.get(slot + key, empty.get(key, (0, 0, 0))) for slot in matiere_regles.SLOTS for key in VECTORS]
    return _f(rows + [v[k] for k in ("CrasseTeinte", "CouleTeinte", "CouleReglage", "PoudreForce", "MacroReglage", "PoudreTeinte")])


def game_maps(model_id, path, size):
    """Cartes du corps après les réglages du jeu : couleur linéaire, rugosité, métal, points de l'atlas."""
    gltf, binary = glb_np.load(path)
    body = glb_np.body(gltf, binary)
    mat = body["materiau"]
    pbr = mat.get("pbrMetallicRoughness", {})
    look = regards.look(model_id, mat.get("name", ""), path)
    grid = (size, size)
    base = np.asarray(glb_np.image(gltf, binary, path, pbr.get("baseColorTexture")).convert("RGB").resize(grid, Image.BOX), dtype=np.float64) / 255
    grey = base.mean(-1, keepdims=True)
    lin = to_linear(np.clip(grey + (base - grey) * look["Saturation"], 0, 1)) * np.array(look["teinte"]) * (1 - 0.5 * look["Grime"])
    rm = glb_np.image(gltf, binary, path, pbr.get("metallicRoughnessTexture"))
    rm = np.asarray(rm.convert("RGB").resize(grid, Image.BOX), dtype=np.float64) / 255 if rm else np.ones((size, size, 3))
    rough = np.clip(rm[..., 1] * look["RoughnessFactor"] * look["RoughnessScale"], 0, 1) * (0.5 + 0.5 * look["WearRoughnessMin"])
    rough = look["RoughnessMin"] + (1 - look["RoughnessMin"]) * rough
    metal = np.maximum(rm[..., 2] * look["MetallicFactor"] * look["MetallicScale"], look["MetallicMin"])
    owner, bary = cuire_masques.rasterize(body["uv"], body["faces"], size)
    inside = owner >= 0
    c, w = body["faces"][owner[inside]], bary[inside]
    turn = lambda a: np.stack([a[:, 0], -a[:, 2], a[:, 1]], 1)
    q = turn((body["p"][c] * w[..., None]).sum(1)) * 100 * matiere_regles.echelle(model_id)
    n = turn((body["n"][c] * w[..., None]).sum(1))
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
    tri = body["p"][body["faces"]]
    area = np.linalg.norm(np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]), axis=1)
    count = np.bincount(owner[inside], minlength=len(area))
    weight = (area / np.maximum(count, 1))[owner[inside]]        # part de peau de chaque pixel : un pixel d'atlas étiré compte plus
    return {"base": lin[inside], "rugosite": rough[inside], "metal": metal[inside], "q": q, "n": n, "dedans": inside, "poids": weight}


def corps(model_id, path, data=None, size=512, maps=None, vu=1.0):
    """Matière du corps entier. maps : cartes déjà lues par game_maps (réglage en boucle) ; vu : 1 de près, 0 au loin, où le grain s'éteint."""
    m = maps or game_maps(model_id, path, size)
    size = m["dedans"].shape[0]
    near = matiere_regles.parametres(model_id, data)
    own = (data or matiere_regles.charger())["modeles"][model_id]
    lib, par, n = library(), vectors(near), len(m["q"])
    mask = np.asarray(Image.open(matiere_regles.masque(model_id)).convert("RGBA").resize((size, size), Image.BOX), dtype=np.float32)[m["dedans"]] / 255
    zone, courbe, q, nr = _f(mask[:, :3]), _f(mask[:, 3]), _f(m["q"]), _f(m["n"])
    uv = np.zeros((n, 2), np.float32)
    lib.bruit_uv(n, _p(q), _p(par), _p(uv))
    bruit = _f(read(np.asarray(Image.open(matiere_regles.BRUIT).convert("L"), dtype=np.float32)[..., None] / 255, uv)[:, 0])
    plan = np.zeros((n, 5), np.float32)
    lib.plans(n, int(own.get("niveau") == "simple"), _p(q), _p(nr), _p(zone), _p(bruit), _p(par), _p(plan))
    ton, lead = np.full(n, 0.5, np.float32), zone.argmax(1)
    for i, slot in enumerate(matiere_regles.SLOTS):
        at = np.flatnonzero((lead == i) & (zone.max(1) > 0.4))
        if slot in near["planches"] and len(at):
            sheet = np.asarray(Image.open(matiere_regles.planche(near["planches"][slot])).convert("RGB"), dtype=np.float32)[..., 2:] / 255
            ton[at] = read(sheet, plan[at, :2])[:, 0] * plan[at, 4] + read(sheet, plan[at, 2:4])[:, 0] * (1 - plan[at, 4])
    piece = np.zeros((n, 2), np.float32)
    if near["pieces"]:
        px = np.asarray(Image.open(matiere_regles.pieces(model_id)).resize((size, size), Image.BOX), dtype=np.float32)[m["dedans"]]
        piece = _f(px[:, 2:] / 127.5 - 1.00392)
    out = np.zeros((n, 9), np.float32)
    args = [_f(m["base"]), _f(m["rugosite"]), _f(m["metal"])]
    lib.matiere(n, *(_p(a) for a in args), _p(zone), _p(courbe), _p(nr), _p(bruit), _p(ton), _p(piece), _p(par), ctypes.c_float(vu), _p(out))
    return {**m, "slot": np.where(zone.max(1) > 0.9, lead, -1), "couleur": out[:, :3].astype(np.float64), "rug": out[:, 3], "met": out[:, 4],
            "nu": out[:, 5], "crasse": out[:, 6], "filet": out[:, 7], "poudre": out[:, 8], "ton": ton}


def torsion(model_id, path, data=None, size=256, pas=1.0):
    """Ce que l'ondulation fait aux planches : (part de peau repliée, part étirée ou tassée plus de 2 fois), sur le plan qui domine."""
    m = game_maps(model_id, path, size)
    own = (data or matiere_regles.charger())["modeles"][model_id]
    lib, par, n = library(), vectors(matiere_regles.parametres(model_id, data)), len(m["q"])
    mask = np.asarray(Image.open(matiere_regles.masque(model_id)).convert("RGBA").resize((size, size), Image.BOX), dtype=np.float32)[m["dedans"]] / 255
    zone, nr = _f(mask[:, :3]), _f(m["n"])
    noise = np.asarray(Image.open(matiere_regles.BRUIT).convert("L"), dtype=np.float32)[..., None] / 255
    side = np.cross(m["n"], np.eye(3)[np.abs(m["n"]).argmin(1)])
    side /= np.linalg.norm(side, axis=1, keepdims=True)
    axes = (side, np.cross(m["n"], side))

    def at(q, wave):
        q, uv, plan = _f(q), np.zeros((n, 2), np.float32), np.zeros((n, 5), np.float32)
        lib.bruit_uv(n, _p(q), _p(par), _p(uv))
        bruit = _f(read(noise, uv)[:, 0]) if wave else np.full(n, 0.5, np.float32)
        lib.plans(n, int(own.get("niveau") == "simple"), _p(q), _p(nr), _p(zone), _p(bruit), _p(par), _p(plan))
        return np.where(plan[:, 4:] >= 0.5, plan[:, :2], plan[:, 2:4]).astype(np.float64)

    slope = lambda wave: np.stack([(at(m["q"] + pas * a, wave) - at(m["q"] - pas * a, wave)) for a in axes], -1)
    flat, bent = slope(False), slope(True)
    keep = (zone.max(1) > 0.5) & (np.abs(np.linalg.det(flat)) > 1e-9) & (np.abs(bent).max((1, 2)) < 0.3)     # un changement de plan n'est pas un pli
    ratio = bent[keep] @ np.linalg.inv(flat[keep])
    sizes, w = np.linalg.svd(ratio, compute_uv=False), m["poids"][keep] / m["poids"][keep].sum()
    return float(w[np.linalg.det(ratio) <= 0].sum()), float(w[(sizes[:, 0] > 2) | (sizes[:, 1] < 0.5)].sum())


def radome():
    """Lumière du Radôme au couchant : (diffuse, reflet du ciel), pour une surface moyenne. Un métal n'y renvoie que le ciel, bien plus sombre."""
    def read_json(*p):
        with open(os.path.join(HERE, "..", "..", "..", *p), encoding="utf-8") as f:
            return json.load(f)
    r, a = read_json("unreal", "BestSlayer", "Data", "arena_render_radome.json"), read_json("assets", "data", "arena_radome.json")
    fill, k = read_json("unreal", "BestSlayer", "Data", "presentation.json")["character_fill"], {**a["look_aaa"], **a["look_dusk"]}
    grey = lambda c: float(np.dot(material_look.tint_linear(c) if isinstance(c, str) else c, LUM))
    lux = k["sun_energy"] * r["sun_lux_per_energy"] * grey(k["sun_color"]) + k["rim_energy"] * r["rim_lux_per_energy"] * grey(k["rim_color"]) + fill["lux"] * grey(fill["color"])
    ciel = k["ambient_energy"] * r["sky_light_per_energy"] * (grey(k["sky"]["zenith"]) + grey(k["sky"]["horizon"])) / 2
    return lux / 4 / np.pi + ciel, ciel


def clarte(couleur, metal, rugosite):
    """Clarté vue au Radôme : un cristal qui perd son métal garde sa teinte mais devient pâle, et seule cette mesure le voit."""
    diffus, ciel = radome()
    y, reflet = couleur @ LUM, ciel + (diffus - ciel) * rugosite ** 2       # une surface rugueuse étale aussi le soleil
    return y * (1 - metal) * diffus + (0.04 * (1 - metal) + y * metal) * reflet
